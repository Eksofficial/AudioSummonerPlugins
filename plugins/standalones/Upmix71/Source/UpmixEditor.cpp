#include "UpmixEditor.h"

namespace
{
    constexpr int kW = 860;
    constexpr int kH = Upmix71AudioProcessorEditor::designH;   // (a footer row below the strip)

    // Display and strip rectangles
    const juce::Rectangle<float> displayRect (14.0f, 50.0f, 832.0f, 256.0f);
    const juce::Rectangle<int> fieldRow (30, 58, 800, 22);   // the display's top row: everything in it has this height and this middle line
    const juce::Rectangle<float> stripRect   (14.0f, 318.0f, 832.0f, 162.0f);

    // Room geometry inside the display
    constexpr float roomCx = (float) kW * 0.5f;
    constexpr float roomCy = 188.0f;   // (rings of the top and bottom speakers clear the button row and the caption)
    constexpr float roomRx = 300.0f;
    constexpr float roomRy = 78.0f;

    constexpr float kStart = juce::MathConstants<float>::pi * 1.2f;
    constexpr float kEnd   = juce::MathConstants<float>::pi * 2.8f;

    // Output order: L R C LFE Lb Rb Ls Rs
    const float speakerAngleDeg[8] = { -30.0f, 30.0f, 0.0f, 0.0f, -150.0f, 150.0f, -90.0f, 90.0f };

    juce::Point<float> speakerPos (int ch)
    {
        if (ch == 3)   // LFE sits just right of the front center
            return { roomCx + 92.0f, roomCy - 46.0f };

        const float a = juce::degreesToRadians (speakerAngleDeg[ch]);
        return { roomCx + roomRx * std::sin (a), roomCy - roomRy * std::cos (a) };
    }

    juce::Colour speakerColour (int ch)
    {
        if (ch <= 2) return fab::blue;     // L R C
        if (ch == 3) return fab::violet;   // LFE
        return fab::teal;                  // Lb Rb Ls Rs
    }

    float levelFraction (float linear)
    {
        const float db = juce::Decibels::gainToDecibels (linear, -60.0f);   // (the ring covers 0 to -40 dB: -60 made a 6 dB move look like a tenth of the ring)
        return juce::jlimit (0.0f, 1.0f, (db + 40.0f) / 40.0f);
    }
}

Upmix71AudioProcessorEditor::Upmix71AudioProcessorEditor (Upmix71AudioProcessor& p)
    : proc (p),
      kCenter  ("CENTER",    " %",  0, fab::blue),
      kFront   ("FRONT L/R", " %",  0, fab::blue),
      kSide    ("SIDE",      " %",  0, fab::teal),
      kRear    ("REAR",      " %",  0, fab::teal),
      kWidth   ("WIDTH",     " %",  0, fab::teal),
      kLfe     ("LFE",       " %",  0, fab::violet),
      kCeiling ("CEILING",   " dB", 1, fab::amber),
      kMaster  ("MASTER",    " dB", 1, fab::amber),
      kInC     ("IN CENTRE", " %",  0, fab::blue),
      kInS     ("IN SURR",   " %",  0, fab::teal),
      kInL     ("IN LFE",    " %",  0, fab::violet),
      kBSide   ("SIDE LVL",  " %",  0, fab::teal),
      kBSideW  ("S.WIDTH",   " %",  0, fab::teal),
      kBRear   ("REAR LVL",  " %",  0, fab::teal),
      kBRearW  ("R.WIDTH",   " %",  0, fab::teal),
      kDrift   ("DRIFT",     " %",  0, fab::teal),
      kRate    ("RATE",      " Hz", 2, fab::teal),
      kDark    ("DARK",      " %",  0, fab::teal),
      kSeed    ("SEED",      "",    0, fab::teal),
      kcFront    ("FRONT L/R", " %",  0, fab::blue),
      kcCentre   ("CENTRE",    " %",  0, fab::blue),
      kcSurround ("SURROUND",  " %",  0, fab::teal),
      kcDepth    ("DEPTH",     " %",  0, fab::teal),
      kcDecorr   ("DECORR",    " %",  0, fab::teal),
      kcDark     ("REAR DARK", " %",  0, fab::teal),
      kcRoom     ("ROOM",      " %",  0, fab::amber),
      kcSize     ("SIZE",      " %",  0, fab::amber),
      kcDecay    ("DECAY",     " s",  2, fab::amber),
      kcPunch    ("PUNCH",     " %",  0, fab::violet),
      kcBass     ("BASS",      " %",  0, fab::violet),
      modeSwitch (p.apvts, "mode", "UPMIX", "AMBIENCE BED", "CANOPY"),
      sMono    ("MONO SOURCE", fab::blue),
      sPreview ("HEADPHONE PREVIEW", fab::teal),
      undo (*this, p.editorState, p.presetParams())
{
    // Undo / Redo, licence, store link, hover help
    undoButton.onClick = [this] { undo.step (true); };
    redoButton.onClick = [this] { undo.step (false); };
    undoButton.setTooltip ("Undo (Ctrl/Cmd + Z)");
    redoButton.setTooltip ("Redo (Ctrl/Cmd + Shift + Z)");
    undo.ignore (&undoButton); undo.ignore (&redoButton);
    addAndMakeVisible (undoButton);
    addAndMakeVisible (redoButton);
    addChildComponent (storeLink);   // (visible once the store link is set)
    licenseButton.onClick = [this]
    {
        sk::lic::showDialog (*this, "Upmix71", [this] (const juce::String& k) { return proc.activateLicense (k); },
                             [this] { licenseButton.setVisible (false); });
    };
    licenseButton.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
    proc.recheckLicense();
    addChildComponent (licenseButton);
    licenseButton.setVisible (! proc.licensed.load());
    addAndMakeVisible (sPreview);
    setWantsKeyboardFocus (true);
    fab::applyStyle();
    addAndMakeVisible (styleSwitch);
    addAndMakeVisible (presetBar);
    helpButton.accent = [] { return fab::blue; };
    helpButton.ink    = [] { return fab::text; };
    helpButton.edge   = [] { return fab::border; };
    helpButton.fill   = [] { return fab::bar; };
    addAndMakeVisible (helpButton);
    for (int i = 0; i < Upmix71AudioProcessor::numPresets; ++i)
        presetBar.names.add (Upmix71AudioProcessor::presetNames[i]);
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

    addAndMakeVisible (kCenter);
    addAndMakeVisible (kFront);
    addAndMakeVisible (kSide);
    addAndMakeVisible (kRear);
    addAndMakeVisible (kWidth);
    addAndMakeVisible (kLfe);
    addAndMakeVisible (kCeiling);
    addAndMakeVisible (kMaster);
    addAndMakeVisible (kInC);
    addAndMakeVisible (kInS);
    addAndMakeVisible (kInL);
    addAndMakeVisible (sMono);
    for (auto* k : { &kBSide, &kBSideW, &kBRear, &kBRearW, &kDrift, &kRate, &kDark, &kSeed })
    {
        addChildComponent (*k);
        k->setScale (0.8f);
    }
    for (auto* k : { &kcFront, &kcCentre, &kcSurround, &kcDepth, &kcDecorr, &kcDark, &kcRoom, &kcSize, &kcDecay, &kcPunch, &kcBass })
    {
        addChildComponent (*k);
        k->setScale (0.8f);
    }
    modeSwitch.setFitNames (true);
    for (auto* s : { &sMono, &sPreview }) s->setPill (64.0f, (float) fieldRow.getHeight(), 9.0f);
    addAndMakeVisible (modeSwitch);
    addAndMakeVisible (sourceButton);
    sourceButton.setTooltip (proc.paramHelp ("source"));
    sourceButton.onClick = [this]
    {
        if (auto* sp = proc.apvts.getParameter ("source"))
        {
            sp->beginChangeGesture();
            sp->setValueNotifyingHost (sp->convertTo0to1 ((float) ((proc.sourceChoice() + 1) % 4)));
            sp->endChangeGesture();
        }
    };

    auto& s = proc.apvts;

    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "center",  kCenter));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "front",   kFront));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "side",    kSide));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "rear",    kRear));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "width",   kWidth));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "lfe",     kLfe));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "inCenter",   kInC));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "inSurround", kInS));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "inLfe",      kInL));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "ceiling", kCeiling));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "master",  kMaster));

    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "bedSideLevel", kBSide));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "bedSideWidth", kBSideW));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "bedRearLevel", kBRear));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "bedRearWidth", kBRearW));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "bedDrift",     kDrift));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "bedDriftRate", kRate));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "bedDark",      kDark));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "bedSeed",      kSeed));
    {
        const std::pair<FabKnob*, int> cn[] = { { &kcFront, cny::pFront }, { &kcCentre, cny::pCentre }, { &kcSurround, cny::pSurround }, { &kcDepth, cny::pDepth },
            { &kcDecorr, cny::pDecorr }, { &kcDark, cny::pRearDark }, { &kcRoom, cny::pRoom }, { &kcSize, cny::pRoomSize }, { &kcDecay, cny::pRoomDecay },
            { &kcPunch, cny::pPunch }, { &kcBass, cny::pBass } };
        for (const auto& k : cn)
        {
            sliderAtts.push_back (std::make_unique<SliderAtt> (s, Upmix71AudioProcessor::cnyId (k.second), *k.first));
            k.first->setDoubleClickReturnValue (true, (double) (upl::isLevelId (Upmix71AudioProcessor::cnyId (k.second).toRawUTF8()) ? upl::legacyPercent (cny::kParams[k.second].def) : cny::kParams[k.second].def));
            k.first->setTooltip (proc.paramHelp (Upmix71AudioProcessor::cnyId (k.second)));
        }
    }

    buttonAtts.push_back (std::make_unique<ButtonAtt> (s, "mono", sMono));
    buttonAtts.push_back (std::make_unique<ButtonAtt> (s, "preview", sPreview));
    // the level dials follow the dB law (UpmixLaw.h) and say what they do in dB, in every mode
    for (auto* k : { &kCenter, &kFront, &kSide, &kRear, &kLfe, &kBSide, &kBRear, &kInC, &kInS, &kInL, &kcFront, &kcCentre, &kcSurround, &kcRoom, &kcBass })
        k->valueText = [this] (double pct) -> juce::String
        {
            const double db = upl::db (pct * 0.01, true);
            const juce::String d = db > -100.0 ? juce::String (db, 1) + " dB" : juce::String ("off");
            return d;
        };

    const std::pair<juce::Component*, const char*> helps[] = {
        { &kCenter, "center" }, { &kFront, "front" }, { &kSide, "side" }, { &kRear, "rear" }, { &kWidth, "width" },
        { &kLfe, "lfe" }, { &kInC, "inCenter" }, { &kInS, "inSurround" }, { &kInL, "inLfe" }, { &kCeiling, "ceiling" }, { &kMaster, "master" }, { &sMono, "mono" }, { &sPreview, "preview" },
        { &kBSide, "bedSideLevel" }, { &kBSideW, "bedSideWidth" }, { &kBRear, "bedRearLevel" }, { &kBRearW, "bedRearWidth" },
        { &kDrift, "bedDrift" }, { &kRate, "bedDriftRate" }, { &kDark, "bedDark" }, { &kSeed, "bedSeed" }, { &modeSwitch, "mode" } };
    for (auto& h : helps)
        if (auto* tc = dynamic_cast<juce::SettableTooltipClient*> (h.first)) tc->setTooltip (proc.paramHelp (h.second));
    presetBar.setTooltip ("Click for the list (and your own presets); the arrows step through.");

    // Double-click a knob to return it to its default
    kCenter.setDoubleClickReturnValue  (true, 0.0);
    kFront.setDoubleClickReturnValue   (true, 100.0);
    kSide.setDoubleClickReturnValue    (true, 0.0);
    kRear.setDoubleClickReturnValue    (true, 0.0);
    kWidth.setDoubleClickReturnValue   (true, 100.0);
    kLfe.setDoubleClickReturnValue     (true, 0.0);
    kCeiling.setDoubleClickReturnValue (true, 0.0);
    kMaster.setDoubleClickReturnValue  (true, 0.0);
    kInC.setDoubleClickReturnValue     (true, 100.0);
    kInS.setDoubleClickReturnValue     (true, 100.0);
    kInL.setDoubleClickReturnValue     (true, 100.0);
    kBSide.setDoubleClickReturnValue   (true, (double) upl::legacyPercent (80.0f));
    kBSideW.setDoubleClickReturnValue  (true, 100.0);
    kBRear.setDoubleClickReturnValue   (true, (double) upl::legacyPercent (70.0f));
    kBRearW.setDoubleClickReturnValue  (true, 100.0);
    kDrift.setDoubleClickReturnValue   (true, 30.0);
    kRate.setDoubleClickReturnValue    (true, 0.08);
    kDark.setDoubleClickReturnValue    (true, 50.0);
    kSeed.setDoubleClickReturnValue    (true, 1.0);

    shownBed = proc.isBedMode();
    shownCanopy = proc.isCanopyMode();
    applyModeLayout();
    sk::motion::finishEditor (*this, ambient, "Upmix71");   // ambient layer + shift = fine on every slider
    startTimerHz (30);
}

Upmix71AudioProcessorEditor::~Upmix71AudioProcessorEditor()
{
    stopTimer();
}

void Upmix71AudioProcessorEditor::timerCallback()
{
    presetBar.setState (proc.getPresetIndex(), proc.presetIsEdited());
    if (presetBar.overrideName != proc.editorState.userPreset) { presetBar.overrideName = proc.editorState.userPreset; presetBar.repaint(); }
    undo.tick();
    {
        static const char* const names[4] = { "AUTO", "STEREO", "QUAD", "5.1" };
        const juce::String t = juce::String ("SOURCE: ") + names[juce::jlimit (0, 3, proc.sourceChoice())];
        if (sourceButton.getButtonText() != t) sourceButton.setButtonText (t);
    }
    if (proc.isBedMode() != shownBed || proc.isCanopyMode() != shownCanopy)
    {
        shownBed = proc.isBedMode();
        shownCanopy = proc.isCanopyMode();
        applyModeLayout();
    }
    undoButton.setEnabled (undo.canUndo());
    redoButton.setEnabled (undo.canRedo());
    const bool stereoOut = proc.outputChannels() == 2;
    sPreview.setEnabled (! stereoOut);
    sPreview.setAlpha (stereoOut ? grimoire::dimmed (0.5f) : 1.0f);
    repaint();
}

void Upmix71AudioProcessorEditor::styleChanged()
{
    fab::applyStyle();
    repaint();
    for (auto* c : getChildren())
        c->repaint();
}

void Upmix71AudioProcessorEditor::applyModeLayout()
{
    for (auto* k : { &kSide, &kRear, &kWidth, &kInC, &kInS, &kInL })
        k->setVisible (! shownBed && ! shownCanopy);
    for (auto* k : { &kCenter, &kFront, &kLfe })
        k->setVisible (! shownCanopy);   // (Canopy has its own Front, Centre and Bass)
    sourceButton.setVisible (! shownBed);   // Upmix and Canopy
    for (auto* k : { &kBSide, &kBSideW, &kBRear, &kBRearW, &kDrift, &kRate, &kDark, &kSeed })
        k->setVisible (shownBed);
    for (auto* k : { &kcFront, &kcCentre, &kcSurround, &kcDepth, &kcDecorr, &kcDark, &kcRoom, &kcSize, &kcDecay, &kcPunch, &kcBass })
        k->setVisible (shownCanopy);
    for (auto* k : { &kCenter, &kFront, &kLfe, &kCeiling, &kMaster, &kInC, &kInS, &kInL, &kSide, &kRear, &kWidth })
        k->setScale (0.8f);
    resized();
    repaint();
}

void Upmix71AudioProcessorEditor::resized()
{
    ambient.setBounds (getLocalBounds());
    const int x0   = 14;
    const int y    = 354;
    const int h    = 120;

    if (shownCanopy)
    {
        // 13 compact knobs: FRONT | SURROUND | ROOM | PUNCH, BASS | OUTPUT
        const int cell = 64;
        FabKnob* knobs[13] = { &kcFront, &kcCentre, &kcSurround, &kcDepth, &kcDecorr, &kcDark, &kcRoom, &kcSize, &kcDecay, &kcPunch, &kcBass, &kCeiling, &kMaster };
        for (int i = 0; i < 13; ++i)
            knobs[i]->setBounds (x0 + cell * i, y, cell, h);
    }
    else if (shownBed)
    {
        // 13 compact knobs: FRONT | SIDES, REARS | MOTION | BASS | OUTPUT
        const int cell = 64;
        FabKnob* knobs[13] = { &kFront, &kCenter, &kBSide, &kBSideW, &kBRear, &kBRearW, &kDrift, &kRate, &kDark, &kSeed, &kLfe, &kCeiling, &kMaster };
        for (int i = 0; i < 13; ++i)
            knobs[i]->setBounds (x0 + cell * i, y, cell, h);
    }
    else
    {
        // 11 knobs: FRONT | INPUT (a 5.1 or quad source's own channels) | SURROUND | BASS | OUTPUT
        FabKnob* knobs[11] = { &kCenter, &kFront, &kInC, &kInS, &kInL, &kSide, &kRear, &kWidth, &kLfe, &kCeiling, &kMaster };
        const float cell = 832.0f / 11.0f;
        for (int i = 0; i < 11; ++i)
            {
            const int l = juce::roundToInt ((float) x0 + cell * (float) i), r = juce::roundToInt ((float) x0 + cell * (float) (i + 1));
            knobs[i]->setBounds (l, y, r - l, h);
        }
    }

    // SOUND FIELD | mode | source ... headphone preview (its right edge over the limiter's)
    modeSwitch.setBounds (fieldRow.withX (130).withWidth (290));
    sourceButton.setBounds (fieldRow.withX (440).withWidth (116));
    sPreview.setBounds (fieldRow.withTrimmedLeft (fieldRow.getWidth() - 208));

    sMono.setBounds (kW - 20 - 170, 8, 170, 24);
    styleSwitch.setBounds (kW - 20 - 170 - 16 - 140, 8, 140, 24);
    presetBar.setBounds (160, 7, 244, 26);
    helpButton.setBounds (408, 8, 24, 24);
    undoButton.setBounds (438, 7, 28, 26);
    redoButton.setBounds (470, 7, 28, 26);
    licenseButton.setBounds (14, kH - 30, 190, 22);
    storeLink.setBounds (kW - 14 - 240, kH - 30, 240, 22);
}

juce::Rectangle<float> Upmix71AudioProcessorEditor::clearSoloBounds() const
{
    return { 372.0f, displayRect.getBottom() - 26.0f, 104.0f, 20.0f };   // beside the line about soloing
}

int Upmix71AudioProcessorEditor::speakerAt (juce::Point<float> p) const
{
    for (int ch = 0; ch < Upmix71AudioProcessor::numOut; ++ch)
    {
        const auto c = speakerPos (ch);

        if (ch == 3)
        {
            if (std::abs (p.x - c.x) <= 17.0f && std::abs (p.y - c.y) <= 17.0f)
                return ch;
        }
        else if (p.getDistanceFrom (c) <= 20.0f)
        {
            return ch;
        }
    }

    return -1;
}

void Upmix71AudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    if (proc.anySoloActive() && clearSoloBounds().contains (e.position))
    {
        proc.clearSolos();
        return;
    }

    const int ch = speakerAt (e.position);
    if (ch >= 0)
        proc.soloPress (ch, ! e.mods.isShiftDown());   // click toggles, Shift+click solos only this one
}

void Upmix71AudioProcessorEditor::mouseMove (const juce::MouseEvent& e)
{
    const bool overClear = proc.anySoloActive() && clearSoloBounds().contains (e.position);
    setMouseCursor ((overClear || speakerAt (e.position) >= 0) ? juce::MouseCursor::PointingHandCursor
                                                                : juce::MouseCursor::NormalCursor);
}

void Upmix71AudioProcessorEditor::drawSpeaker (juce::Graphics& g, int ch, bool glowPass)
{
    const auto c   = speakerPos (ch);
    const float lv = levelFraction (proc.getMeterLevel (ch));
    const auto col = speakerColour (ch);

    const bool anySolo = proc.anySoloActive();
    const bool soloed  = proc.isSoloed (ch);
    const bool dimmed  = anySolo && ! soloed;

    if (glowPass)
    {
        if (lv > 0.05f)
        {
            g.setGradientFill (juce::ColourGradient (col.withAlpha (0.28f * lv), c.x, c.y,
                                                     col.withAlpha (0.0f), c.x + 28.0f, c.y, true));
            g.fillEllipse (c.x - 28.0f, c.y - 28.0f, 56.0f, 56.0f);
        }
        return;
    }

    // Level ring (a small 270-degree meter around the speaker)
    juce::Path track;
    track.addCentredArc (c.x, c.y, 23.0f, 23.0f, 0.0f, kStart, kEnd, true);
    g.setColour (fab::track);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    if (lv > 0.01f)
    {
        juce::Path ring;
        ring.addCentredArc (c.x, c.y, 23.0f, 23.0f, 0.0f, kStart, kStart + lv * (kEnd - kStart), true);
        g.setColour (dimmed ? col.interpolatedWith (fab::displayTop, 0.55f) : col);
        g.strokePath (ring, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));
    }

    // Body
    juce::Colour body    = fab::body.interpolatedWith (col, 0.10f + 0.32f * lv);
    juce::Colour outline = fab::outline.interpolatedWith (col, 0.55f * juce::jmax (lv, 0.15f));
    if (dimmed)
    {
        body    = fab::dimBody;
        outline = fab::faint;
    }

    if (ch == 3)
    {
        const juce::Rectangle<float> r (c.x - 14.0f, c.y - 14.0f, 28.0f, 28.0f);
        g.setColour (body);
        grimoire::fillBox (g, r, 7.0f);
        g.setColour (outline);
        grimoire::drawBox (g, r.reduced (0.5f), 7.0f, 1.0f);
    }
    else
    {
        const juce::Rectangle<float> r (c.x - 15.0f, c.y - 15.0f, 30.0f, 30.0f);
        g.setColour (body);
        g.fillEllipse (r);
        g.setColour (outline);
        g.drawEllipse (r.reduced (0.5f), 1.0f);
    }

    if (soloed)
    {
        g.setColour (fab::solo);
        g.drawEllipse (c.x - 19.0f, c.y - 19.0f, 38.0f, 38.0f, 2.0f);
    }

    // Label
    const juce::String name (Upmix71AudioProcessor::channelNames[ch]);
    g.setColour (soloed ? fab::solo : (dimmed ? fab::dimText : fab::text));
    g.setFont (fab::sans (name.length() > 2 ? 9.0f : 10.0f, true));
    fab::fitText (g, name, juce::Rectangle<float> (c.x - 20.0f, c.y - 10.0f, 40.0f, 20.0f),
                juce::Justification::centred);
}

void Upmix71AudioProcessorEditor::paint (juce::Graphics& g)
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
        grimoire::title (g, "Upmix ", "7.1", juce::Rectangle<float> (20.0f, 2.0f, 160.0f, 38.0f), 22.0f);

    }
    else
    {
        juce::AttributedString title;
        title.setJustification (juce::Justification::centredLeft);
        title.append ("UPMIX ", fab::sans (15.0f, true), fab::text);
        title.append ("7.1",    fab::sans (15.0f, true), fab::blue);
        title.draw (g, juce::Rectangle<float> (20.0f, 0.0f, 120.0f, 40.0f));


    }

    // ---------- Sound field display ----------
    g.setGradientFill (juce::ColourGradient (fab::displayTop, 0.0f, displayRect.getY(),
                                             fab::displayBot, 0.0f, displayRect.getBottom(), false));
    grimoire::fillBox (g, displayRect, 10.0f);
    g.setColour (fab::border);
    grimoire::drawBox (g, displayRect.reduced (0.5f), 10.0f, 1.0f);

    // Guide rings
    g.setColour (fab::faint);
    for (float sc : { 1.0f, 0.62f, 0.30f })
        g.drawEllipse (roomCx - roomRx * sc, roomCy - roomRy * sc, roomRx * sc * 2.0f, roomRy * sc * 2.0f, 1.0f);

    // Grimoire: the sound field becomes a summoning circle
    if (grimoire::on())
    {
        g.setColour (grimoire::col::fg.withAlpha (0.16f));
        for (int i = 0; i < 48; ++i)
        {
            const float a = (float) i / 48.0f * juce::MathConstants<float>::twoPi;
            const float k = (i % 2) ? 1.03f : 1.06f;
            g.drawLine (roomCx + roomRx * std::sin (a), roomCy - roomRy * std::cos (a),
                        roomCx + roomRx * k * std::sin (a), roomCy - roomRy * k * std::cos (a), 1.0f);
        }
        juce::Path pent;
        for (int i = 0; i <= 5; ++i)
        {
            const float a = (float) ((i * 2) % 5) / 5.0f * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::halfPi;
            const float x = roomCx + std::cos (a) * roomRx * 0.58f, y = roomCy + std::sin (a) * roomRy * 0.58f;
            if (i == 0) pent.startNewSubPath (x, y); else pent.lineTo (x, y);
        }
        g.setColour (grimoire::col::ember.withAlpha (0.30f));
        g.strokePath (pent, juce::PathStrokeType (1.0f));
    }

    // Spokes from the listener to each speaker
    g.setColour (fab::spoke);
    for (int ch = 0; ch < Upmix71AudioProcessor::numOut; ++ch)
    {
        const auto c = speakerPos (ch);
        g.drawLine (roomCx, roomCy, c.x, c.y, 1.0f);
    }

    // Listener
    g.setColour (fab::listenerFill);
    g.fillEllipse (roomCx - 9.0f, roomCy - 9.0f, 18.0f, 18.0f);
    g.setColour (fab::listenerLine);
    g.drawEllipse (roomCx - 9.0f, roomCy - 9.0f, 18.0f, 18.0f, 1.0f);
    juce::Path nose;
    nose.addTriangle (roomCx, roomCy - 15.0f, roomCx - 4.0f, roomCy - 10.0f, roomCx + 4.0f, roomCy - 10.0f);
    g.fillPath (nose);

    // Display captions
    g.setColour (fab::dim);
    g.setFont (fab::caps (9.0f));
    fab::fitText (g, "SOUND FIELD", fieldRow.withWidth (96).toFloat(), juce::Justification::centredLeft);

    g.setFont (fab::sans (9.0f));
    if (grimoire::on()) g.setFont (grimoire::italic (14.0f));
    fab::fitText (g, grimoire::on() ? "Click speakers to solo or unsolo them, Shift+click to solo only one"
                               : "Click speakers to solo / unsolo   //   Shift+click solos only one",
                juce::Rectangle<float> (displayRect.getX() + 16.0f, displayRect.getBottom() - 24.0f, 540.0f, 16.0f),
                juce::Justification::centredLeft);

    // Speakers: glow underneath first, then bodies
    for (int ch = 0; ch < Upmix71AudioProcessor::numOut; ++ch)
        drawSpeaker (g, ch, true);
    for (int ch = 0; ch < Upmix71AudioProcessor::numOut; ++ch)
        drawSpeaker (g, ch, false);

    // Limiter readout
    {
        const float grDb   = juce::Decibels::gainToDecibels (proc.getGainReduction(), -60.0f);   // 0 or negative
        const float grFrac = juce::jlimit (0.0f, 1.0f, -grDb / 12.0f);
        const float gx     = displayRect.getRight() - 16.0f;
        const float gy     = displayRect.getBottom() - 16.0f;

        g.setColour (fab::amber);
        g.setFont (fab::caps (10.0f));
        fab::fitText (g, juce::String (grDb, 1) + " dB", juce::Rectangle<float> (gx - 60.0f, gy - 8.0f, 60.0f, 16.0f),
                    juce::Justification::centredRight);

        const juce::Rectangle<float> barR (gx - 160.0f, gy - 4.0f, 90.0f, 8.0f);
        g.setColour (fab::barBg);
        grimoire::fillBox (g, barR, 4.0f);
        if (grFrac > 0.001f)
        {
            g.setColour (fab::amber);
            grimoire::fillBox (g, barR.withWidth (juce::jmax (8.0f, barR.getWidth() * grFrac)), 4.0f);
        }

        g.setColour (fab::dim);
        g.setFont (fab::caps (9.0f));
        fab::fitText (g, "LIMITER", juce::Rectangle<float> (gx - 230.0f, gy - 8.0f, 62.0f, 16.0f),
                    juce::Justification::centredRight);
    }

    // Clear solo pill
    if (proc.anySoloActive())
    {
        const auto r = clearSoloBounds();
        g.setColour (grimoire::lightOn() ? grimoire::col::ember : fab::solo);   // (the pale solo gold cannot be read on parchment)
        grimoire::drawBox (g, r.reduced (0.5f), 2.0f, 1.0f);
        g.setFont (fab::caps (9.0f));
        fab::fitText (g, "CLEAR SOLO", r, juce::Justification::centred);
    }

    // ---------- Bottom strip ----------
    g.setColour (fab::strip);
    grimoire::fillBox (g, stripRect, 10.0f);
    g.setColour (fab::border);
    grimoire::drawBox (g, stripRect.reduced (0.5f), 10.0f, 1.0f);

    struct Section { const char* name; int start; int count; juce::Colour col; };
    const Section upmixSections[] = {
        { "FRONT",    0, 2, fab::blue   },
        { "INPUT",    2, 3, fab::blue   },
        { "SURROUND", 5, 3, fab::teal   },
        { "BASS",     8, 1, fab::violet },
        { "OUTPUT",   9, 2, fab::amber  }
    };
    const Section bedSections[] = {
        { "FRONT",    0, 2, fab::blue   },
        { "SURROUND", 2, 4, fab::teal   },
        { "MOTION",   6, 4, fab::teal   },
        { "BASS",    10, 1, fab::violet },
        { "OUTPUT",  11, 2, fab::amber  }
    };

    const Section canopySections[] = {
        { "FRONT",    0, 2, fab::blue   },
        { "SURROUND", 2, 4, fab::teal   },
        { "ROOM",     6, 3, fab::amber  },
        { "PUNCH / BASS", 9, 2, fab::violet },
        { "OUTPUT",  11, 2, fab::amber  }
    };

    const bool wide = shownBed || shownCanopy;
    const float cell = stripRect.getWidth() / (wide ? 13.0f : 11.0f);
    const Section* secs = shownCanopy ? canopySections : (shownBed ? bedSections : upmixSections);
    for (int si = 0; si < 5; ++si)
    {
        const auto& s = secs[si];
        const float x0 = stripRect.getX() + cell * (float) s.start + 12.0f;
        const float x1 = stripRect.getX() + cell * (float) (s.start + s.count) - 12.0f;

        g.setColour (s.col.interpolatedWith (fab::dim, 0.35f));
        g.setFont (fab::caps (9.0f));
        fab::fitText (g, s.name, juce::Rectangle<float> (x0, stripRect.getY() + 10.0f, x1 - x0, 16.0f),
                    juce::Justification::centred);

        g.setColour (s.col.interpolatedWith (fab::strip, 0.62f));
        g.fillRect (x0, stripRect.getY() + 30.0f, x1 - x0, 1.0f);
    }

   #ifdef GRIMOIRE_LIGHT
    grimoire::lightFrame (g, getLocalBounds().toFloat());
   #endif
    grimoire::credit (g, juce::Rectangle<float> (stripRect.getX() + 4.0f, stripRect.getBottom() + 5.0f, stripRect.getWidth() - 8.0f, 16.0f),
                      fab::dim.withAlpha (0.8f));
}
