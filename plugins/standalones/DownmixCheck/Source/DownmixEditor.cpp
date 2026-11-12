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
    constexpr int cell = 104;

    const char* modeNames[4] = { "7.1", "5.1", "STEREO", "MONO" };
    const char* flagNames[4] = { "PHASE COLLAPSE", "MONO LOSS", "CLIP RISK", "LFE LOST" };
    const uint32_t flagBits[4] = { dmx::flagPhaseCollapse, dmx::flagMonoLoss, dmx::flagClipRisk, dmx::flagLfeLost };

    const char* flagTips[4] = {
        "Phase collapse: left and right of this fold-down are out of phase (correlation below -0.3), so on a mono or single speaker they will cancel. Look for inverted surrounds or LFE.",
        "Mono loss: summed to mono, this fold-down drops by more than 6 dB. Wide or out-of-phase material is cancelling.",
        "Clip risk: the un-normalised fold-down goes over 0 dBFS. Turn on Normalise, lower the output trim, or pull the surrounds down.",
        "LFE lost: the LFE has signal but this fold-down leaves it out. Turn on Fold LFE to keep it, or check that the bass is not only in the LFE."
    };

    float dbFraction (float db) { return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); }

    juce::String dbText (float db, int dec = 1)
    {
        return db <= -100.0f ? juce::String ("--") : juce::String (db, dec);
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
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (fab::border);
        g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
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
      listenSeg ({ "7.1", "5.1", "STEREO", "MONO" }, fab::blue, 16.0f),
      coefSeg ({ "ITU", "LOUD", "DOLBY", "CUSTOM" }, fab::teal, 10.0f),
      bassSeg ({ "OFF", "SPEAKERS" }, fab::violet, 10.0f),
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
        if (auto* tc = dynamic_cast<juce::SettableTooltipClient*> (h.first)) tc->setTooltip (proc.paramHelp (h.second));
    presetBar.setTooltip ("Click for the list (and your own presets); the arrows step through.");

    kCentre.setDoubleClickReturnValue  (true, -3.0);
    kSide.setDoubleClickReturnValue    (true, -3.0);
    kRear.setDoubleClickReturnValue    (true, -3.0);
    kLfeFold.setDoubleClickReturnValue (true, 0.0);
    kTrim.setDoubleClickReturnValue    (true, 0.0);
    kXover.setDoubleClickReturnValue   (true, 80.0);
    kCeiling.setDoubleClickReturnValue (true, -3.0);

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
        k->setAlpha (custom ? 1.0f : 0.5f);
    }
    const bool foldOn = raw ("foldLfe") > 0.5f;
    kLfeFold.setAlpha (foldOn ? 1.0f : 0.45f);
    kXover.setAlpha ((int) raw ("bassMode") == dmx::bassSpeakers ? 1.0f : 0.45f);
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
    drawPanel (g, metersRect);
    drawCaption (g, "INPUT LEVELS  (peak + RMS)", { metersRect.getX() + 16.0f, metersRect.getY() + 8.0f, 240.0f, 16.0f });

    const int listen = juce::jlimit (0, dmx::kNumModes - 1, an.listenMode);
    const uint32_t gone = an.mode[listen].disappearMask;
    const float cw = (metersRect.getWidth() - 24.0f) / 8.0f;
    const float top = metersRect.getY() + 32.0f, h = 88.0f;

    for (int ch = 0; ch < dmx::kNumCh; ++ch)
    {
        const float cx = metersRect.getX() + 12.0f + cw * ((float) ch + 0.5f);
        const juce::Rectangle<float> bar (cx - 9.0f, top, 18.0f, h);
        const auto col = speakerColour (ch);
        const bool cancels = (gone & (1u << ch)) != 0;

        g.setColour (fab::barBg);
        g.fillRoundedRectangle (bar, 3.0f);

        const float pk = dbFraction (an.inPeakDb[ch]), rms = dbFraction (an.inRmsDb[ch]);
        if (pk > 0.002f)
        {
            g.setColour (col.withAlpha (0.28f));
            g.fillRoundedRectangle (bar.withTop (bar.getBottom() - h * pk), 3.0f);
        }
        if (rms > 0.002f)
        {
            g.setColour (col);
            g.fillRoundedRectangle (bar.reduced (4.0f, 0.0f).withTop (bar.getBottom() - h * rms), 2.0f);
        }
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

    g.setColour (gone != 0 ? fab::amber : fab::dim);
    g.setFont (fab::sans (9.0f));
    g.drawText (gone != 0 ? "Amber names: cancel against another channel in this fold-down"
                          : "Peak dB under each name. Amber name = cancels in the fold-down",
                juce::Rectangle<float> (metersRect.getX() + 14.0f, metersRect.getBottom() - 18.0f, metersRect.getWidth() - 28.0f, 14.0f),
                juce::Justification::centredLeft, false);
}

void DownmixCheckAudioProcessorEditor::drawAnalysis (juce::Graphics& g)
{
    drawPanel (g, analysisRect);
    const int listen = juce::jlimit (0, dmx::kNumModes - 1, an.listenMode);
    const auto& m = an.mode[listen];

    drawCaption (g, juce::String ("ANALYSIS   //   ") + modeNames[listen], { analysisRect.getX() + 16.0f, analysisRect.getY() + 8.0f, 300.0f, 16.0f });

    struct Read { const char* name; juce::String value; bool warn; };
    const Read reads[4] = {
        { "LEVEL LOSS",    dbText (m.levelLossDb) + " dB",                          m.levelLossDb < -6.0f },
        { "CORRELATION",   juce::String (m.correlation, 2),                          (m.flags & dmx::flagPhaseCollapse) != 0 },
        { "MONO COLLAPSE", dbText (m.monoCollapseDb) + " dB",                        (m.flags & dmx::flagMonoLoss) != 0 },
        { "FOLD PEAK",     dbText (m.foldPeakDb) + " dBFS",                          (m.flags & dmx::flagClipRisk) != 0 } };

    const float w = analysisRect.getWidth() / 4.0f;
    for (int i = 0; i < 4; ++i)
    {
        auto r = juce::Rectangle<float> (analysisRect.getX() + w * (float) i, analysisRect.getY() + 28.0f, w, 58.0f);
        g.setColour (reads[i].warn ? fab::amber : fab::text);
        g.setFont (fab::sans (17.0f, true));
        g.drawFittedText (reads[i].value, r.removeFromTop (34.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        drawCaption (g, reads[i].name, r.removeFromTop (16.0f), juce::Justification::centred);
    }

    // Flag lights
    for (int i = 0; i < 4; ++i)
    {
        const auto r = juce::Rectangle<float> (analysisRect.getX() + w * (float) i, analysisRect.getY() + 92.0f, w, 24.0f);
        const bool on = (m.flags & flagBits[i]) != 0;
        const juce::Colour lc = on ? juce::Colour (0xffe0602b) : fab::track;
        const juce::Point<float> c (r.getX() + 20.0f, r.getCentreY());
        if (on)
        {
            g.setGradientFill (juce::ColourGradient (lc.withAlpha (0.35f), c.x, c.y, lc.withAlpha (0.0f), c.x + 13.0f, c.y, true));
            g.fillEllipse (c.x - 13.0f, c.y - 13.0f, 26.0f, 26.0f);
        }
        g.setColour (lc);
        g.fillEllipse (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f);
        g.setColour (hoverFlag == i ? fab::text : fab::border);
        g.drawEllipse (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f, 1.0f);
        g.setColour (on ? fab::text : fab::dim);
        g.setFont (fab::caps (9.0f));
        g.drawFittedText (flagNames[i], r.withTrimmedLeft (30.0f).withTrimmedRight (4.0f).toNearestInt(),
                          juce::Justification::centredLeft, 1, 0.7f);
    }

    // Tip line: the hovered light, else the active flags, else all clear
    juce::String tip;
    if (hoverFlag >= 0)
        tip = flagTips[hoverFlag];
    else
    {
        int count = 0;
        for (int i = 0; i < 4; ++i)
            if (m.flags & flagBits[i]) { if (count == 0) tip = flagTips[i]; ++count; }
        if (count == 0) tip = "No problems found for this listen mode. Hover a light to see what it checks.";
        else if (count > 1) tip << "   (+" << (count - 1) << " more)";
    }
    g.setColour (m.flags != 0 && hoverFlag < 0 ? fab::text : fab::dim);
    g.setFont (fab::sans (10.0f));
    g.drawFittedText (tip, juce::Rectangle<float> (analysisRect.getX() + 16.0f, analysisRect.getY() + 122.0f,
                                                    analysisRect.getWidth() - 32.0f, 42.0f).toNearestInt(),
                      juce::Justification::topLeft, 3, 1.0f);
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
    g.fillRoundedRectangle (bar, 4.0f);
    if (fr > 0.001f)
    {
        g.setColour (fab::amber);
        g.fillRoundedRectangle (bar.withWidth (juce::jmax (8.0f, bar.getWidth() * fr)), 4.0f);
    }
    g.setColour (fab::amber);
    g.setFont (fab::caps (10.0f));
    g.drawText ("-" + juce::String (an.lfeGainReductionDb, 1) + " dB", juce::Rectangle<float> (x, y + 32.0f, w, 16.0f), juce::Justification::centredLeft, false);

    drawCaption (g, "LFE LEVEL (RMS)", { x, y + 56.0f, w, 14.0f });
    const juce::Rectangle<float> bar2 (x, y + 76.0f, w, 8.0f);
    g.setColour (fab::barBg);
    g.fillRoundedRectangle (bar2, 4.0f);
    const float lf = dbFraction (an.lfeRmsDb);
    if (lf > 0.002f)
    {
        g.setColour (fab::violet);
        g.fillRoundedRectangle (bar2.withWidth (juce::jmax (8.0f, bar2.getWidth() * lf)), 4.0f);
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
        g.setColour (fab::border);
        g.fillRect (0, 40, kW, 1);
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
        const char* sub[4] = { "full bed", "film mix", "TV / laptop", "single speaker" };
        const int li = listenSeg.getIndex();
        g.setColour (fab::dim);
        g.setFont (fab::sans (9.0f));
        g.drawText (sub[juce::jlimit (0, 3, li)], juce::Rectangle<float> (300.0f, listenRect.getY() + 4.0f, 240.0f, 14.0f),
                    juce::Justification::centredRight, false);
    }

    drawMeters (g);
    drawAnalysis (g);

    // ---------- Strips ----------
    struct Section { const char* name; int start; int count; juce::Colour col; };
    auto strip = [&] (juce::Rectangle<float> r, std::initializer_list<Section> secs)
    {
        g.setColour (fab::strip);
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (fab::border);
        g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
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

    grimoire::credit (g, juce::Rectangle<float> (guardRect.getX() + 4.0f, guardRect.getBottom() + 4.0f, guardRect.getWidth() - 8.0f, 16.0f),
                      fab::dim.withAlpha (0.8f));
}
