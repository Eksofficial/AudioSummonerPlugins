#include "DownmixEditor.h"

namespace
{
    constexpr int kW = DownmixCheckAudioProcessorEditor::designW;
    constexpr int kH = DownmixCheckAudioProcessorEditor::designH;

    const juce::Rectangle<float> listenRect   (14.0f,  48.0f, 832.0f,  72.0f);
    const juce::Rectangle<float> metersRect   (14.0f, 128.0f, 330.0f, 170.0f);
    const juce::Rectangle<float> analysisRect (352.0f, 128.0f, 494.0f, 170.0f);
    const juce::Rectangle<float> foldRect     (14.0f, 306.0f, 832.0f, 152.0f);
    const juce::Rectangle<float> guardRect    (14.0f, 466.0f, 832.0f, 152.0f);
    const juce::Rectangle<float> lowRect      (14.0f, 626.0f, 832.0f,  84.0f);
    constexpr int cell = 104;

    const char* modeNames[5] = { "7.1", "5.1", "STEREO", "MONO", "QUAD" };


    float dbFraction (float db) { return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); }

    juce::String dbText (float db, int dec = 1)
    {
        return db <= -100.0f ? juce::String ("--") : (dec > 0 ? juce::String (db, dec) : juce::String (juce::roundToInt (db)));   // (juce::String (db, 0) would write every decimal)
    }

    juce::Colour speakerColour (int ch)
    {
        if (ch <= 2) return fab::blue;
        if (ch == 3) return fab::violet;
        return fab::teal;
    }

    void drawPanel (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setGradientFill (juce::ColourGradient (fab::displayTop, 0.0f, r.getY(), fab::displayBot, 0.0f, r.getBottom(), false));
        grimoire::fillBox (g, r, 10.0f);
        g.setColour (fab::border);
        grimoire::drawBox (g, r.reduced (0.5f), 10.0f, 1.0f);
    }

    void drawCaption (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Justification j = juce::Justification::centredLeft)
    {
        g.setColour (fab::dim);
        g.setFont (fab::caps (9.0f));
        g.drawFittedText (t, r.toNearestInt(), j, 1, 0.8f);
    }
}

DownmixCheckAudioProcessorEditor::DownmixCheckAudioProcessorEditor (DownmixCheckAudioProcessor& p)
    : proc (p),
      listenSeg ({ "7.1", "5.1", "STEREO", "MONO", "QUAD" }, fab::blue, 16.0f),
      coefSeg ({ "ITU", "LOUD", "DOLBY", "CUSTOM", "LT/RT" }, fab::teal, 10.0f),
      bassSeg ({ "OFF", "SPEAKERS" }, fab::violet, 10.0f),
      viewSeg ({ "LEVELS", "ACTIVITY" }, fab::blue, 9.0f),
      kCentre  ("CENTRE",   " dB", 1, fab::teal),
      kSide    ("SIDE",     " dB", 1, fab::teal),
      kRear    ("REAR",     " dB", 1, fab::teal),
      kLfeFold ("LFE LEVEL", " dB", 1, fab::violet),
      kTrim    ("TRIM",     " dB", 1, fab::amber),
      kXover   ("CROSSOVER", " Hz", 0, fab::violet),
      kCeiling ("CEILING",  " dB", 1, fab::amber),
      sFoldLfe   ("FOLD LFE IN", fab::violet),
      sNormalise ("NORMALISE", fab::amber),
      sLowpass   ("LFE LOW-PASS 120 HZ", fab::violet),
      sPolarity  ("INVERT LFE", fab::violet),
      sMute      ("MUTE LFE", fab::violet),
      sBypass    ("BYPASS", fab::amber),
      undo (*this, p.editorState, p.presetParams())
{
    undoButton.onClick = [this] { undo.step (true); };
    redoButton.onClick = [this] { undo.step (false); };
    undoButton.setTooltip ("Undo (Ctrl/Cmd + Z)");
    redoButton.setTooltip ("Redo (Ctrl/Cmd + Shift + Z)");
    undo.ignore (&undoButton); undo.ignore (&redoButton);
    addAndMakeVisible (undoButton);
    addAndMakeVisible (redoButton);
    addChildComponent (storeLink);
    setWantsKeyboardFocus (true);
    fab::applyStyle();
    addAndMakeVisible (styleSwitch);
    addAndMakeVisible (presetBar);
    helpButton.accent = [] { return fab::blue; };
    helpButton.ink    = [] { return fab::text; };
    helpButton.edge   = [] { return fab::border; };
    helpButton.fill   = [] { return fab::bar; };
    addAndMakeVisible (helpButton);

    for (int i = 0; i < DownmixCheckAudioProcessor::numPresets; ++i)
        presetBar.names.add (DownmixCheckAudioProcessor::presetNames[i]);
    presetBar.onSelect = [this] (int i) { proc.applyPreset (i); presetBar.setState (i, false); };
    presetBar.addExtraItems = [this] (juce::PopupMenu& m) { sk::extra::addUserPresetItems (m, proc.userPresets, proc.editorState.userPreset, 1000); };
    presetBar.onExtra = [this] (int r)
    {
        sk::extra::handleMenu (r, 1000, *this, proc.userPresets, proc.presetParams(), proc.editorState.userPreset,
                               [this] { presetBar.overrideName = proc.editorState.userPreset; presetBar.repaint(); });
    };
    presetBar.overrideName = proc.editorState.userPreset;
    presetBar.setState (proc.getPresetIndex(), proc.presetIsEdited());
    setSize (kW, kH);

    for (auto* c : std::initializer_list<juce::Component*> { &listenSeg, &coefSeg, &bassSeg, &kCentre, &kSide, &kRear, &kLfeFold, &kTrim,
                                                              &kXover, &kCeiling, &sFoldLfe, &sNormalise, &sLowpass, &sPolarity, &sMute, &sBypass })
        addAndMakeVisible (c);

    auto& s = proc.apvts;
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "customCentreDb", kCentre));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "customSideDb",   kSide));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "customRearDb",   kRear));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "lfeFoldDb",      kLfeFold));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "outputTrimDb",   kTrim));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "xoverHz",        kXover));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "lfeCeilingDb",   kCeiling));

    buttonAtts.push_back (std::make_unique<ButtonAtt> (s, "foldLfe",     sFoldLfe));
    buttonAtts.push_back (std::make_unique<ButtonAtt> (s, "normalise",   sNormalise));
    buttonAtts.push_back (std::make_unique<ButtonAtt> (s, "lfeLowpass",  sLowpass));
    buttonAtts.push_back (std::make_unique<ButtonAtt> (s, "lfePolarity", sPolarity));
    buttonAtts.push_back (std::make_unique<ButtonAtt> (s, "lfeMute",     sMute));
    buttonAtts.push_back (std::make_unique<ButtonAtt> (s, "bypass",      sBypass));

    bindSegment (listenSeg, "listenMode", listenAtt);
    bindSegment (coefSeg,   "coefSet",    coefAtt);
    bindSegment (bassSeg,   "bassMode",   bassAtt);

    const std::pair<juce::Component*, const char*> helps[] = {
        { &listenSeg, "listenMode" }, { &coefSeg, "coefSet" }, { &bassSeg, "bassMode" },
        { &kCentre, "customCentreDb" }, { &kSide, "customSideDb" }, { &kRear, "customRearDb" }, { &kLfeFold, "lfeFoldDb" },
        { &kTrim, "outputTrimDb" }, { &kXover, "xoverHz" }, { &kCeiling, "lfeCeilingDb" }, { &sFoldLfe, "foldLfe" },
        { &sNormalise, "normalise" }, { &sLowpass, "lfeLowpass" }, { &sPolarity, "lfePolarity" }, { &sMute, "lfeMute" },
        { &sBypass, "bypass" } };
    for (auto& h : helps)
    {
        if (auto* tc = dynamic_cast<juce::SettableTooltipClient*> (h.first)) tc->setTooltip (proc.paramHelp (h.second));
        if (auto* p = proc.apvts.getParameter (h.second)) sk::help::setTipTitle (*h.first, p->getName (48));   // the tip card's heading
    }
    presetBar.setTooltip ("Click for the list (and your own presets); the arrows step through.");

    kCentre.setDoubleClickReturnValue  (true, -3.0);
    kSide.setDoubleClickReturnValue    (true, -3.0);
    kRear.setDoubleClickReturnValue    (true, -3.0);
    kLfeFold.setDoubleClickReturnValue (true, 0.0);
    kTrim.setDoubleClickReturnValue    (true, 0.0);
    kXover.setDoubleClickReturnValue   (true, 80.0);
    kCeiling.setDoubleClickReturnValue (true, -3.0);

    viewSeg.onPick = [this] (int i)
    {
        activityView = i == 1;
        viewSeg.setIndex (i);
        clearButton.setVisible (activityView);
        for (auto& b : polButtons) b.setVisible (! activityView);   // the inversion toggles belong to the meters; they sat on the first ACTIVITY row
        repaint();
    };
    viewSeg.setTooltip ("LEVELS: the meters now. ACTIVITY: the last 60 seconds of every channel, one row each, to see which speakers carry the scene and when it opens up.");
    clearButton.setButtonText ("CLEAR");
    clearButton.setTooltip ("Forget the last 60 seconds of activity and start again.");
    clearButton.onClick = [this] { proc.clearActivity(); actCount = 0; repaint(); };
    addAndMakeVisible (viewSeg);
    addChildComponent (clearButton);
    for (size_t k = 0; k < fixButtons.size(); ++k)
    {
        const int row = (int) k / 2, slot = (int) k % 2;
        fixButtons[k].onClick = [this, row, slot] { applyFix (row, slot); };
        addChildComponent (fixButtons[k]);
    }
    {   // polarity toggles under the meters
        static const char* ids[8] = { "polL", "polR", "polC", nullptr, "polLs", "polRs", "polLsr", "polRsr" };
        for (int c = 0; c < 8; ++c)
        {
            if (ids[c] == nullptr) continue;
            addAndMakeVisible (polButtons[(size_t) c]);
            polAtts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ids[c], polButtons[(size_t) c]));
            polButtons[(size_t) c].setTooltip (proc.paramHelp (ids[c]));
            sk::help::setTipTitle (polButtons[(size_t) c], juce::String ("Invert ") + DownmixCheckAudioProcessor::channelNames[c]);
        }
    }
    an = proc.getAnalysis();
    sk::motion::finishEditor (*this, ambient, "DownmixCheck");   // ambient layer + shift = fine on every slider
    startTimerHz (30);
}

DownmixCheckAudioProcessorEditor::~DownmixCheckAudioProcessorEditor()
{
    stopTimer();
}

void DownmixCheckAudioProcessorEditor::bindSegment (DmxSegment& seg, const char* id, std::unique_ptr<juce::ParameterAttachment>& att)
{
    auto* param = proc.apvts.getParameter (id);
    jassert (param != nullptr);
    auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param);
    att = std::make_unique<juce::ParameterAttachment> (*ranged, [&seg] (float v) { seg.setIndex ((int) std::lround (v)); });
    att->sendInitialUpdate();
    seg.onPick = [a = att.get()] (int i) { a->setValueAsCompleteGesture ((float) i); };
}

void DownmixCheckAudioProcessorEditor::timerCallback()
{
    an = proc.getAnalysis();   // lock-free snapshot, polled from the message thread
    if (activityView) actCount = proc.getActivity (actBins);

    updateVerdict();

    presetBar.setState (proc.getPresetIndex(), proc.presetIsEdited());
    if (presetBar.overrideName != proc.editorState.userPreset) { presetBar.overrideName = proc.editorState.userPreset; presetBar.repaint(); }
    undo.tick();
    undoButton.setEnabled (undo.canUndo());
    redoButton.setEnabled (undo.canRedo());

    auto raw = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const bool custom = (int) raw ("coefSet") == dmx::coefCustom;
    for (auto* k : { &kCentre, &kSide, &kRear })
    {
        k->setEnabled (custom);
        k->setAlpha (custom ? 1.0f : grimoire::dimmed (0.5f));
    }
    const bool foldOn = raw ("foldLfe") > 0.5f;
    kLfeFold.setAlpha (foldOn ? 1.0f : grimoire::dimmed (0.45f));
    kXover.setAlpha ((int) raw ("bassMode") == dmx::bassSpeakers ? 1.0f : grimoire::dimmed (0.45f));
    repaint();
}

void DownmixCheckAudioProcessorEditor::styleChanged()
{
    fab::applyStyle();
    repaint();
    for (auto* c : getChildren())
        c->repaint();
}

void DownmixCheckAudioProcessorEditor::resized()
{
    ambient.setBounds (getLocalBounds());
    listenSeg.setBounds (28, 68, 520, 44);
    coefSeg.setBounds (570, 80, 262, 32);
    viewSeg.setBounds ((int) metersRect.getRight() - 12 - 150, (int) metersRect.getY() + 4, 150, 22);
    clearButton.setBounds ((int) metersRect.getRight() - 12 - 150 - 58, (int) metersRect.getY() + 6, 52, 18);

    // fold-down strip
    {
        const int y = (int) foldRect.getY() + 30, x0 = (int) foldRect.getX();
        kCentre.setBounds  (x0 + cell * 0, y, cell, 120);
        kSide.setBounds    (x0 + cell * 1, y, cell, 120);
        kRear.setBounds    (x0 + cell * 2, y, cell, 120);
        kLfeFold.setBounds (x0 + cell * 3, y, cell, 120);
        kTrim.setBounds    (x0 + cell * 4, y, cell, 120);
        sFoldLfe.setBounds   (x0 + cell * 5 + 20, y + 28, 240, 24);
        sNormalise.setBounds (x0 + cell * 5 + 20, y + 64, 240, 24);
    }
    // LFE guard strip
    {
        const int y = (int) guardRect.getY() + 30, x0 = (int) guardRect.getX();
        bassSeg.setBounds (x0 + 14, y + 8, 180, 30);
        kXover.setBounds   (x0 + cell * 2, y, cell, 120);
        kCeiling.setBounds (x0 + cell * 3, y, cell, 120);
        sLowpass.setBounds  (x0 + cell * 4 + 8, y + 12, 190, 24);
        sPolarity.setBounds (x0 + cell * 4 + 8, y + 48, 190, 24);
        sMute.setBounds     (x0 + cell * 4 + 8, y + 84, 190, 24);
    }

    {   // 1.15.0: an inversion toggle under each meter, between the bar and the name
        const float cw = (metersRect.getWidth() - 24.0f) / 8.0f;
        for (int c = 0; c < dmx::kNumCh; ++c)
            if (c != dmx::chLFE)
                polButtons[(size_t) c].setBounds ((int) (metersRect.getX() + 12.0f + cw * ((float) c + 0.5f)) - 9, (int) metersRect.getY() + 27, 18, 14);
    }
    for (size_t k = 0; k < fixButtons.size(); ++k)   // 1.3: the verdict's fix buttons, three rows of two, at the right of the analysis panel
    {
        const int row = (int) k / 2, slot = (int) k % 2;
        fixButtons[k].setBounds ((int) analysisRect.getRight() - 12 - 2 * 96 - 6 + slot * 102, (int) analysisRect.getY() + 98 + 22 * row + 2, 96, 18);
    }
    sBypass.setBounds (kW - 20 - 160, 8, 160, 24);
    styleSwitch.setBounds (kW - 20 - 160 - 10 - 130, 8, 130, 24);
    presetBar.setBounds (190, 7, 244, 26);
    helpButton.setBounds (438, 8, 24, 24);
    undoButton.setBounds (466, 7, 26, 26);
    redoButton.setBounds (494, 7, 26, 26);
    storeLink.setBounds (kW - 14 - 240, kH - 22, 240, 20);
}

int DownmixCheckAudioProcessorEditor::flagAt (juce::Point<float> p) const
{
    const float w = analysisRect.getWidth() / 4.0f;
    for (int i = 0; i < 4; ++i)
        if (juce::Rectangle<float> (analysisRect.getX() + w * (float) i, analysisRect.getY() + 92.0f, w, 24.0f).contains (p))
            return i;
    return -1;
}

void DownmixCheckAudioProcessorEditor::mouseMove (const juce::MouseEvent& e)
{
    const int f = flagAt (e.position);
    if (f != hoverFlag) { hoverFlag = f; repaint(); }
}

void DownmixCheckAudioProcessorEditor::mouseExit (const juce::MouseEvent&)
{
    if (hoverFlag != -1) { hoverFlag = -1; repaint(); }
}

void DownmixCheckAudioProcessorEditor::drawMeters (juce::Graphics& g)
{
    if (activityView) { drawActivity (g); return; }
    drawPanel (g, metersRect);
    drawCaption (g, "INPUT LEVELS", { metersRect.getX() + 16.0f, metersRect.getY() + 8.0f, 150.0f, 16.0f });

    const int listen = juce::jlimit (0, dmx::kNumModes - 1, an.listenMode);
    const uint32_t gone = an.mode[listen].disappearMask;
    const float cw = (metersRect.getWidth() - 24.0f) / 8.0f;
    const float top = metersRect.getY() + 46.0f, h = 74.0f;   // (the inversion toggles sit above the bars)

    for (int ch = 0; ch < dmx::kNumCh; ++ch)
    {
        const float cx = metersRect.getX() + 12.0f + cw * ((float) ch + 0.5f);
        const juce::Rectangle<float> bar (cx - 9.0f, top, 18.0f, h);
        const auto col = speakerColour (ch);
        const bool cancels = (gone & (1u << ch)) != 0;

        g.setColour (fab::barBg);
        grimoire::fillBox (g, bar, 3.0f);

        const float pk = dbFraction (an.inPeakDb[ch]), rms = dbFraction (an.inRmsDb[ch]);
        if (pk > 0.002f)
        {
            g.setColour (col.withAlpha (0.28f));
            grimoire::fillBox (g, bar.withTop (bar.getBottom() - h * pk), 3.0f);
        }
        if (rms > 0.002f)
        {
            g.setColour (col);
            grimoire::fillBox (g, bar.reduced (4.0f, 0.0f).withTop (bar.getBottom() - h * rms), 2.0f);
        }
        if (grimoire::on())   // meter embers (SkAnim.h): a channel at the clip line throws sparks
            embers.feed ({ cx, bar.getBottom() - h * pk - 2.0f }, an.inPeakDb[ch] > -1.0f ? 1.0f : 0.0f, 0.0f, -1.0f, ch);
        if (pk > 0.002f)
        {
            g.setColour (an.inPeakDb[ch] > -0.5f ? fab::amber : fab::text);
            g.fillRect (bar.getX(), bar.getBottom() - h * pk - 1.0f, bar.getWidth(), 2.0f);
        }

        g.setColour (cancels ? fab::amber : fab::text);
        g.setFont (fab::sans (10.0f, true));
        g.drawText (DownmixCheckAudioProcessor::channelNames[ch], juce::Rectangle<float> (cx - cw * 0.5f, top + h + 4.0f, cw, 14.0f),
                    juce::Justification::centred, false);
        g.setColour (fab::dim);
        g.setFont (fab::sans (8.5f));
        g.drawText (dbText (an.inPeakDb[ch], 0), juce::Rectangle<float> (cx - cw * 0.5f, top + h + 18.0f, cw, 12.0f),
                    juce::Justification::centred, false);
    }

    if (grimoire::on()) embers.draw (g, fab::amber, fab::text);
    g.setColour (gone != 0 ? fab::amber : fab::dim);
    g.setFont (fab::sans (9.0f));
    g.drawText (gone != 0 ? "Amber names: cancel against another channel in this fold-down"
                          : "Peak + RMS; peak dB under each name. Amber name = cancels",
                juce::Rectangle<float> (metersRect.getX() + 14.0f, metersRect.getBottom() - 18.0f, metersRect.getWidth() - 28.0f, 14.0f),
                juce::Justification::centredLeft, false);
}

namespace
{
    const char* const kChanNames[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };

    juce::String channelList (uint32_t mask)
    {
        juce::StringArray a;
        for (int c = 0; c < 8; ++c) if (mask & (1u << c)) a.add (kChanNames[c]);
        return a.joinIntoString (", ");
    }

    // the worst pair, in words: which two channels, and how little of their power survives
    juce::String pairText (const dmx::Issue& i)
    {
        if (i.pairA < 0 || i.pairB < 0) return i.channels ? " Cancelling: " + channelList (i.channels) + "." : juce::String();
        return juce::String (" ") + kChanNames[i.pairA] + " + " + kChanNames[i.pairB] + " cancel (keep " + juce::String (juce::roundToInt (std::pow (10.0f, i.pairKeepDb / 10.0f) * 100.0f)) + " % of their power).";
    }

    juce::String issueText (const dmx::Issue& i)
    {
        switch (i.kind)
        {
            case dmx::issueClip:    return "Clip risk: this fold-down peaks at " + juce::String (i.amount, 1) + " dBFS and will clip.";
            case dmx::issuePhase:   return "Phase collapse (" + juce::String (i.amount, 2) + "): left and right cancel when summed." + pairText (i);
            case dmx::issueMono:    return "Mono loss: sums " + juce::String (juce::roundToInt (-i.amount)) + " dB quieter; wide or out-of-phase parts cancel." + pairText (i);
            case dmx::issueLfeLost: return i.amount >= 0.5f ? "LFE lost: the LFE has signal, and leaving it out drops the low end by " + juce::String (i.amount, 1) + " dB."
                                                         : juce::String ("LFE lost: the LFE has signal, but this fold-down leaves it out.");
            case dmx::issueLoss:    return "Quiet fold-down: " + juce::String (juce::roundToInt (-i.amount)) + " dB under the input.";
            case dmx::issueCentre:  return "Centre buried: in this fold-down the centre (dialogue) sits " + juce::String (juce::roundToInt (-i.amount)) + " dB lower against the rest than in the 7.1.";
            case dmx::issueLrImbalance:  return "Left / right imbalance: one front channel is " + juce::String (i.amount, 1) + " dB louder than the other.";
            case dmx::issueSurImbalance: return "Surround imbalance: the left and right surrounds differ by " + juce::String (i.amount, 1) + " dB.";
            default:                return i.pairA >= 0 ? "Cancelling channels:" + pairText (i) : "Cancelling: " + channelList (i.channels) + ". Check their polarity in your mix.";
        }
    }

    juce::String fixLabel (const dmx::Fix& f)
    {
        switch (f.action)
        {
            case dmx::fixNormalise:     return "NORMALISE";
            case dmx::fixTrimDown:      return "TRIM -" + juce::String (juce::roundToInt (f.value)) + " dB";
            case dmx::fixTrimUp:        return "TRIM +" + juce::String (juce::roundToInt (f.value)) + " dB";
            case dmx::fixFoldLfe:       return "FOLD LFE IN";
            case dmx::fixLfePolarity:   return "FLIP LFE";
            case dmx::fixCoefDolby:     return "DOLBY STYLE";
            case dmx::fixSurroundsDown: return "SURROUNDS " + juce::String (juce::roundToInt (f.value)) + " dB";
            case dmx::fixFlipChannel:   return juce::String ("FLIP ") + kChanNames[juce::jlimit (0, 7, (int) f.value)];
            case dmx::fixCentreUp:      return "CENTRE " + juce::String (f.value, 0) + " dB";
            default:                    return {};
        }
    }

    juce::String fixTip (const dmx::Fix& f)
    {
        switch (f.action)
        {
            case dmx::fixNormalise:     return "Turns on Normalise: the fold-down is lowered just enough that it can never clip.";
            case dmx::fixTrimDown:      return "Lowers the output trim so the peak stays under 0 dBFS.";
            case dmx::fixTrimUp:        return "Raises the output trim to make up for the quiet fold-down.";
            case dmx::fixFoldLfe:       return "Turns on Fold LFE so the bass in the LFE is kept in this fold-down.";
            case dmx::fixLfePolarity:   return "Inverts the LFE's polarity, which stops it cancelling against the other channels.";
            case dmx::fixCoefDolby:     return "Switches the coefficient set to Dolby style, which treats the surrounds in a phase-friendly way.";
            case dmx::fixSurroundsDown: return "Switches to Custom coefficients with the side and rear surrounds at -9 dB, so wide material cancels less.";
            case dmx::fixFlipChannel:   return "Inverts this one channel (the toggle under its meter), which is what a surround recorded out of phase needs. Only the channel that cancels is touched.";
            case dmx::fixCentreUp:      return "Switches to Custom coefficients with the centre 3 dB higher (the side and rear values stay as they are), so dialogue keeps its place in the fold-down.";
            default:                    return {};
        }
    }
}

void DownmixCheckAudioProcessorEditor::updateVerdict()
{
    const int listen = juce::jlimit (0, dmx::kNumModes - 1, an.listenMode);
    verdict = dmx::makeVerdict (an.mode[listen], proc.buildParams(), an.lrImbalanceDb, an.surImbalanceDb);
    bool active = false; for (int c = 0; c < dmx::kNumCh; ++c) if (an.inRmsDb[c] > -50.0f) active = true;
    checker.update (verdict, listen, active, 1.0 / 30.0);   // (the editor timer runs at 30 Hz)
    checker.filter (verdict);                              // a fix that already failed is not offered again
    for (int row = 0; row < 3; ++row)
        for (int slot = 0; slot < 2; ++slot)
        {
            auto& b = fixButtons[(size_t) (row * 2 + slot)];
            const bool show = row < verdict.n && slot < verdict.issue[row].nFix;
            if (show)
            {
                const auto& f = verdict.issue[row].fix[slot];
                if (b.getButtonText() != fixLabel (f)) { b.setButtonText (fixLabel (f)); b.setTooltip (fixTip (f)); }
            }
            if (b.isVisible() != show) b.setVisible (show);
        }
}

void DownmixCheckAudioProcessorEditor::applyFix (int row, int slot)
{
    if (row >= verdict.n || slot >= verdict.issue[row].nFix) return;
    dmx::FixTarget t[4];
    checker.begin (verdict.issue[row], verdict.issue[row].fix[slot], juce::jlimit (0, dmx::kNumModes - 1, an.listenMode), verdict);
    const int n = dmx::fixTargets (verdict.issue[row].fix[slot], proc.buildParams(), t);
    for (int k = 0; k < n; ++k)
        if (auto* prm = proc.apvts.getParameter (t[k].id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 (t[k].value));
            prm->endChangeGesture();
        }
}

void DownmixCheckAudioProcessorEditor::drawAnalysis (juce::Graphics& g)
{
    drawPanel (g, analysisRect);
    const int listen = juce::jlimit (0, dmx::kNumModes - 1, an.listenMode);
    const auto& m = an.mode[listen];

    drawCaption (g, juce::String ("ANALYSIS   //   ") + modeNames[listen], { analysisRect.getX() + 16.0f, analysisRect.getY() + 8.0f, 300.0f, 16.0f });

    // the four numbers, small (amber when they are a problem)
    struct Read { const char* name; juce::String value; bool warn; };
    const Read reads[4] = {
        { "LEVEL LOSS",    dbText (m.levelLossDb) + " dB",                          m.levelLossDb < -6.0f },
        { "CORRELATION",   juce::String (m.correlation, 2),                          (m.flags & dmx::flagPhaseCollapse) != 0 },
        { "MONO COLLAPSE", dbText (m.monoCollapseDb) + " dB",                        (m.flags & dmx::flagMonoLoss) != 0 },
        { "FOLD PEAK",     dbText ((m.flags & dmx::flagClipRisk) != 0 ? m.clipPeakDb : m.outPeakDb) + " dBFS", (m.flags & dmx::flagClipRisk) != 0 } };
    const float w = analysisRect.getWidth() / 4.0f;
    for (int i = 0; i < 4; ++i)
    {
        auto r = juce::Rectangle<float> (analysisRect.getX() + w * (float) i, analysisRect.getY() + 26.0f, w, 44.0f);
        g.setColour (reads[i].warn ? fab::amber : fab::text);
        g.setFont (fab::sans (15.0f, true));
        g.drawFittedText (reads[i].value, r.removeFromTop (26.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        drawCaption (g, reads[i].name, r.removeFromTop (14.0f), juce::Justification::centred);
    }

    // the verdict, in plain words
    const juce::Colour good (0xff4fbf8a);
    int problems = 0; for (int k = 0; k < verdict.n; ++k) if (verdict.issue[k].kind <= dmx::issueLfeLost) ++problems;
    const juce::Colour vc = verdict.level == 0 ? good : (verdict.level == 1 ? fab::amber : juce::Colour (0xffe0602b));
    const juce::String head = verdict.level == 0 ? juce::String ("ALL CLEAR   -   nothing to fix in this fold-down")
                            : (verdict.level == 1 ? juce::String ("WORTH A LOOK   -   nothing is broken, but check")
                                                  : juce::String (problems) + (problems == 1 ? " PROBLEM TO FIX" : " PROBLEMS TO FIX") + "   -   use the buttons");
    const juce::Rectangle<float> hr (analysisRect.getX() + 14.0f, analysisRect.getY() + 74.0f, analysisRect.getWidth() - 28.0f, 20.0f);
    g.setColour (vc.withAlpha (0.16f));
    grimoire::fillBox (g, hr, 5.0f);
    g.setColour (vc);
    g.fillEllipse (hr.getX() + 8.0f, hr.getCentreY() - 5.0f, 10.0f, 10.0f);
    g.setFont (fab::caps (10.5f));
    {   // what the last fix did (checked a few seconds after it was pressed)
        const auto& oc = checker.outcome();
        juce::String note; juce::Colour nc = fab::dim;
        if (checker.pending()) { note = "checking the fix: keep playing..."; nc = fab::text; }
        else if (oc.state != 0)
        {
            note = oc.text; nc = oc.state <= 2 ? good : (oc.state == 3 ? fab::amber : juce::Colour (0xffe0602b));
            if (oc.state >= 4) note << "  (undo arrow reverts)";
        }
        const int noteW = note.isEmpty() ? 0 : (int) (hr.getWidth() * 0.55f);
        g.setFont (fab::caps (10.5f));
        g.setColour (vc);
        g.drawFittedText (head, hr.withTrimmedLeft (26.0f).withTrimmedRight ((float) noteW).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        if (noteW > 0)
        {
            g.setColour (nc);
            g.setFont (fab::sans (9.5f));
            g.drawFittedText (note, hr.withTrimmedLeft (hr.getWidth() - (float) noteW).withTrimmedRight (6.0f).toNearestInt(), juce::Justification::centredRight, 1, 0.7f);
        }
    }

    // one row per issue: what is wrong, and the buttons that fix it (the buttons are components)
    for (int row = 0; row < 3 && row < verdict.n; ++row)
    {
        const auto& is = verdict.issue[row];
        const juce::Rectangle<float> rr (analysisRect.getX() + 16.0f, analysisRect.getY() + 98.0f + 22.0f * (float) row, analysisRect.getWidth() - 32.0f - 204.0f, 22.0f);
        g.setColour (is.kind <= dmx::issueLfeLost ? fab::text : fab::dim);
        g.setFont (fab::sans (10.0f));
        juce::String t = issueText (is);
        if (is.nFix == 0 && is.kind <= dmx::issueLfeLost) t << "  Nothing in the plugin fixes it: fix it in your mix.";
        g.drawFittedText (t, rr.toNearestInt(), juce::Justification::centredLeft, 2, 0.8f);
    }
    if (verdict.n > 3)
    {
        g.setColour (fab::dim);
        g.setFont (fab::sans (9.5f));
        g.drawText ("+" + juce::String (verdict.n - 3) + " more", juce::Rectangle<float> (analysisRect.getRight() - 74.0f, analysisRect.getY() + 8.0f, 60.0f, 14.0f), juce::Justification::centredRight, false);
    }
}

void DownmixCheckAudioProcessorEditor::drawActivity (juce::Graphics& g)
{
    // One row per input channel, the last 60 s from left (oldest) to right (now). A cell is lit by the RMS of its 100 ms; a cell under -50 dB is dark.
    // On the right of each row: how much of the minute the channel played, and its mean level while it did.
    drawPanel (g, metersRect);
    drawCaption (g, "ACTIVITY", { metersRect.getX() + 16.0f, metersRect.getY() + 8.0f, 100.0f, 16.0f });

    const float x0 = metersRect.getX() + 40.0f, x1 = metersRect.getRight() - 78.0f;
    const float top = metersRect.getY() + 32.0f, rowH = 15.0f;
    const int px = juce::jmax (1, (int) (x1 - x0));
    const int n = juce::jlimit (0, dmx::kActBins, actCount);

    for (int ch = 0; ch < dmx::kNumCh; ++ch)
    {
        const float y = top + rowH * (float) ch;
        const juce::Rectangle<float> row (x0, y + 1.0f, x1 - x0, rowH - 2.0f);
        g.setColour (fab::barBg);
        grimoire::fillBox (g, row, 2.0f);
        const auto col = speakerColour (ch);
        const uint32_t gone = an.mode[juce::jlimit (0, dmx::kNumModes - 1, an.listenMode)].disappearMask;
        g.setColour ((gone & (1u << ch)) != 0 ? fab::amber : fab::text);
        g.setFont (fab::sans (9.5f, true));
        g.drawText (DownmixCheckAudioProcessor::channelNames[ch], juce::Rectangle<float> (metersRect.getX() + 8.0f, y, 30.0f, rowH), juce::Justification::centredLeft, false);

        if (n > 0)
        {
            // a pixel column covers kActBins / px bins: the loudest of them is shown, the newest bin sits at the right edge
            const float binsPerPx = (float) dmx::kActBins / (float) px;
            for (int c = 0; c < px; ++c)
            {
                const int nb = juce::jmax (1, (int) std::ceil (binsPerPx));
                const int hiBin = dmx::kActBins - 1 - (int) std::floor ((float) (px - 1 - c) * binsPerPx) - (dmx::kActBins - n);
                float m = dmx::kFloorDb;
                for (int k = 0; k < nb; ++k)
                {
                    const int b = hiBin - k;
                    if (b >= 0 && b < n) m = juce::jmax (m, actBins[ch][b]);
                }
                if (m < dmx::kActiveThresholdDb) continue;
                const float a = juce::jlimit (0.15f, 1.0f, (m + 50.0f) / 45.0f);
                g.setColour (col.withAlpha (a));
                g.fillRect (x0 + (float) c, row.getY(), 1.0f, row.getHeight());
            }
            const auto st = dmx::summariseActivity (actBins[ch], n);
            g.setColour (st.activePct > 0.5f ? fab::text : fab::dim);
            g.setFont (fab::sans (9.0f, true));
            g.drawText (juce::String (juce::roundToInt (st.activePct)) + "%", juce::Rectangle<float> (x1 + 6.0f, y, 32.0f, rowH), juce::Justification::centredLeft, false);
            g.setColour (fab::dim);
            g.setFont (fab::sans (8.5f));
            g.drawText (st.activePct > 0.5f ? juce::String (juce::roundToInt (st.meanDb)) : juce::String ("--"), juce::Rectangle<float> (x1 + 38.0f, y, 34.0f, rowH), juce::Justification::centredLeft, false);
        }
    }
    g.setColour (fab::dim);
    g.setFont (fab::sans (8.5f));
    g.drawText ("-60 s", juce::Rectangle<float> (x0, top + rowH * 8.0f + 1.0f, 50.0f, 12.0f), juce::Justification::centredLeft, false);
    g.drawText ("now", juce::Rectangle<float> (x1 - 50.0f, top + rowH * 8.0f + 1.0f, 50.0f, 12.0f), juce::Justification::centredRight, false);
    g.drawText ("% playing  dB", juce::Rectangle<float> (x1 + 6.0f, top + rowH * 8.0f + 1.0f, 72.0f, 12.0f), juce::Justification::centredLeft, false);
    if (n == 0)
    {
        g.setColour (fab::dim);
        g.setFont (fab::sans (10.0f));
        g.drawText ("Play something: the rows fill from the right.", juce::Rectangle<float> (x0, top + rowH * 3.0f, x1 - x0, 20.0f), juce::Justification::centred, false);
    }
}

void DownmixCheckAudioProcessorEditor::drawLowEnd (juce::Graphics& g)
{
    drawPanel (g, lowRect);
    drawCaption (g, "LOW END   //   LFE AGAINST THE MAINS", { lowRect.getX() + 16.0f, lowRect.getY() + 8.0f, 400.0f, 16.0f });

    const float xo = proc.apvts.getRawParameterValue ("xoverHz")->load();
    const bool quiet = an.lfeSharePct <= 0.0f && an.lfeVsMainsDb == 0.0f;

    // the share bar: LFE (violet) and the mains' bass (teal), on the input
    const juce::Rectangle<float> bar (lowRect.getX() + 16.0f, lowRect.getY() + 32.0f, 300.0f, 14.0f);
    g.setColour (fab::barBg);
    grimoire::fillBox (g, bar, 4.0f);
    if (! quiet)
    {
        const float w = bar.getWidth() * juce::jlimit (0.0f, 1.0f, an.lfeSharePct / 100.0f);
        g.setColour (fab::teal);
        grimoire::fillBox (g, bar, 4.0f);
        g.setColour (fab::violet);
        if (w > 1.0f) grimoire::fillBox (g, bar.withWidth (juce::jmax (8.0f, w)), 4.0f);
    }
    g.setColour (fab::text);
    g.setFont (fab::sans (10.5f, true));
    g.drawText (quiet ? juce::String ("no low end playing")
                      : "LFE " + juce::String (juce::roundToInt (an.lfeSharePct)) + " %   |   MAINS " + juce::String (juce::roundToInt (100.0f - an.lfeSharePct)) + " %",
                juce::Rectangle<float> (bar.getX(), bar.getBottom() + 4.0f, bar.getWidth(), 16.0f), juce::Justification::centredLeft, false);
    g.setColour (fab::dim);
    g.setFont (fab::sans (9.0f));
    g.drawText (quiet ? juce::String() : "LFE is " + juce::String (an.lfeVsMainsDb > 0.0f ? "+" : "") + juce::String (an.lfeVsMainsDb, 1) + " dB against the mains' bass",
                juce::Rectangle<float> (bar.getX(), bar.getBottom() + 20.0f, bar.getWidth(), 14.0f), juce::Justification::centredLeft, false);

    // what this fold-down does with it
    const int listen = juce::jlimit (0, dmx::kNumModes - 1, an.listenMode);
    const auto& m = an.mode[listen];
    const bool foldOn = proc.apvts.getRawParameterValue ("foldLfe")->load() > 0.5f;
    const float x = lowRect.getX() + 340.0f;
    drawCaption (g, juce::String ("IN THE ") + modeNames[listen] + " FOLD-DOWN", { x, lowRect.getY() + 28.0f, 240.0f, 14.0f });
    juce::String big, small;
    bool warn = false;
    if (listen == dmx::listen71 || listen == dmx::listen51) { big = "LFE kept"; small = "this listen mode plays the LFE channel"; }
    else if (foldOn) { big = "LFE folded in"; small = "the low end keeps its LFE weight"; }
    else if (quiet || an.lfeSharePct < 1.0f) { big = "nothing lost"; small = "the LFE carries almost none of the low end"; }
    else { big = "-" + juce::String (m.lfeLostDb, 1) + " dB"; small = "of low end lost: the LFE is left out of this fold-down"; warn = m.lfeLostDb >= 3.0f; }
    g.setColour (warn ? fab::amber : fab::text);
    g.setFont (fab::sans (17.0f, true));
    g.drawFittedText (big, juce::Rectangle<float> (x, lowRect.getY() + 42.0f, 150.0f, 24.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    g.setColour (fab::dim);
    g.setFont (fab::sans (9.0f));
    g.drawFittedText (small, juce::Rectangle<float> (x, lowRect.getY() + 64.0f, 250.0f, 14.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);

    g.setColour (fab::dim);
    g.setFont (fab::sans (9.0f));
    g.drawFittedText ("Measured on the input: the seven main channels below the " + juce::String (juce::roundToInt (xo)) + " Hz crossover, against the LFE channel. "
                      "Fold LFE In is the fix when weight is lost.",
                      juce::Rectangle<float> (lowRect.getX() + 612.0f, lowRect.getY() + 30.0f, lowRect.getWidth() - 612.0f - 16.0f, 48.0f).toNearestInt(),
                      juce::Justification::topLeft, 4, 0.9f);
}

void DownmixCheckAudioProcessorEditor::drawGuardReadout (juce::Graphics& g)
{
    // Gain-reduction meter and LFE level, right-hand end of the guard strip
    const float x = guardRect.getX() + cell * 6.0f + 14.0f;
    const float w = guardRect.getRight() - 16.0f - x;
    const float y = guardRect.getY() + 46.0f;

    drawCaption (g, "LFE GAIN REDUCTION", { x, y, w, 14.0f });
    const juce::Rectangle<float> bar (x, y + 20.0f, w, 8.0f);
    const float fr = juce::jlimit (0.0f, 1.0f, an.lfeGainReductionDb / 12.0f);
    g.setColour (fab::barBg);
    grimoire::fillBox (g, bar, 4.0f);
    if (fr > 0.001f)
    {
        g.setColour (fab::amber);
        grimoire::fillBox (g, bar.withWidth (juce::jmax (8.0f, bar.getWidth() * fr)), 4.0f);
    }
    g.setColour (fab::amber);
    g.setFont (fab::caps (10.0f));
    g.drawText ("-" + juce::String (an.lfeGainReductionDb, 1) + " dB", juce::Rectangle<float> (x, y + 32.0f, w, 16.0f), juce::Justification::centredLeft, false);

    drawCaption (g, "LFE LEVEL (RMS)", { x, y + 56.0f, w, 14.0f });
    const juce::Rectangle<float> bar2 (x, y + 76.0f, w, 8.0f);
    g.setColour (fab::barBg);
    grimoire::fillBox (g, bar2, 4.0f);
    const float lf = dbFraction (an.lfeRmsDb);
    if (lf > 0.002f)
    {
        g.setColour (fab::violet);
        grimoire::fillBox (g, bar2.withWidth (juce::jmax (8.0f, bar2.getWidth() * lf)), 4.0f);
    }
    g.setColour (fab::text);
    g.setFont (fab::sans (11.0f, true));
    g.drawText (dbText (an.lfeRmsDb) + " dB", juce::Rectangle<float> (x, y + 88.0f, w, 16.0f), juce::Justification::centredLeft, false);

    // Bass management note under the selector
    const bool bass = (int) proc.apvts.getRawParameterValue ("bassMode")->load() == dmx::bassSpeakers;
    g.setColour (fab::dim);
    g.setFont (fab::sans (9.0f));
    g.drawFittedText (bass ? "Lows of the seven main channels are moved to the LFE (at -10 dB) below the crossover."
                           : "LFE is left as it is. Choose Speakers to check a bass-managed system.",
                      juce::Rectangle<float> (guardRect.getX() + 16.0f, guardRect.getY() + 78.0f, 176.0f, 56.0f).toNearestInt(),
                      juce::Justification::topLeft, 4, 0.9f);
}

void DownmixCheckAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (fab::bg);
    grimoire::backdropWash (g, getLocalBounds().toFloat());   // (Slate: the accent deepens toward the foot)

    // ---------- Top bar ----------
    g.setColour (fab::bar);
    g.fillRect (0, 0, kW, 40);
    g.setColour (fab::border);
    g.fillRect (0, 40, kW, 1);

    if (grimoire::on())
    {
        grimoire::background (g, getLocalBounds().toFloat());
        g.setColour (fab::bar.withAlpha (0.6f));
        g.fillRect (0, 0, kW, 40);
        #ifdef GRIMOIRE_LIGHT
        if (grimoire::lightOn())
        {
            g.setColour (grimoire::col::lineSoft);   // (soft, and inside the frame: the full-width brown rule clashed with it)
            g.fillRect (12, 40, kW - 24, 1);
        }
        else
        #endif
        {
            g.setColour (fab::border);
            g.fillRect (0, 40, kW, 1);
        }
        grimoire::title (g, "Downmix ", "Check", juce::Rectangle<float> (20.0f, 2.0f, 170.0f, 38.0f), 22.0f);
    }
    else
    {
        juce::AttributedString title;
        title.setJustification (juce::Justification::centredLeft);
        title.append ("DOWNMIX ", fab::sans (15.0f, true), fab::text);
        title.append ("CHECK",    fab::sans (15.0f, true), fab::blue);
        title.draw (g, juce::Rectangle<float> (20.0f, 0.0f, 165.0f, 40.0f));
    }

    // ---------- Listen row ----------
    drawPanel (g, listenRect);
    drawCaption (g, "LISTEN AS", { 30.0f, listenRect.getY() + 4.0f, 200.0f, 14.0f });
    drawCaption (g, "FOLD-DOWN COEFFICIENTS", { 572.0f, listenRect.getY() + 4.0f, 260.0f, 14.0f });
    {
        const char* sub[5] = { "full bed", "film mix", "TV / laptop", "single speaker", "L R Ls Rs" };
        const int li = listenSeg.getIndex();
        g.setColour (fab::dim);
        g.setFont (fab::sans (9.0f));
        g.drawText (sub[juce::jlimit (0, 4, li)], juce::Rectangle<float> (300.0f, listenRect.getY() + 4.0f, 240.0f, 14.0f),
                    juce::Justification::centredRight, false);
    }

    drawMeters (g);
    drawAnalysis (g);
    drawLowEnd (g);

    // ---------- Strips ----------
    struct Section { const char* name; int start; int count; juce::Colour col; };
    auto strip = [&] (juce::Rectangle<float> r, std::initializer_list<Section> secs)
    {
        g.setColour (fab::strip);
        grimoire::fillBox (g, r, 10.0f);
        g.setColour (fab::border);
        grimoire::drawBox (g, r.reduced (0.5f), 10.0f, 1.0f);
        for (const auto& s : secs)
        {
            const float x0 = r.getX() + (float) (cell * s.start) + 12.0f;
            const float x1 = r.getX() + (float) (cell * (s.start + s.count)) - 12.0f;
            g.setColour (s.col.interpolatedWith (fab::dim, 0.35f));
            g.setFont (fab::caps (9.0f));
            g.drawFittedText (s.name, juce::Rectangle<float> (x0, r.getY() + 10.0f, x1 - x0, 16.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
            g.setColour (s.col.interpolatedWith (fab::strip, 0.62f));
            g.fillRect (x0, r.getY() + 30.0f, x1 - x0, 1.0f);
        }
    };
    strip (foldRect,  { { "CUSTOM COEFFICIENTS", 0, 3, fab::teal }, { "LFE IN FOLD", 3, 1, fab::violet }, { "OUTPUT", 4, 4, fab::amber } });
    strip (guardRect, { { "LFE GUARD: BASS MANAGEMENT", 0, 3, fab::violet }, { "LFE LIMITER AND CHECKS", 3, 5, fab::amber } });
    drawGuardReadout (g);

   #ifdef GRIMOIRE_LIGHT
    grimoire::lightFrame (g, getLocalBounds().toFloat());
   #endif
    grimoire::credit (g, juce::Rectangle<float> (lowRect.getX() + 4.0f, lowRect.getBottom() + 4.0f, lowRect.getWidth() - 8.0f, 16.0f),
                      fab::dim.withAlpha (0.8f));
}
