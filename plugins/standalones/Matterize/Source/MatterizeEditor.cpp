#include "MatterizeEditor.h"

namespace
{
    constexpr int kW = 940;
    constexpr int kH = 660;

    const juce::Rectangle<int> leftPanel  (12, 12, 248, 616);
    const juce::Rectangle<int> rightPanel (272, 12, 656, 616);

    constexpr int contentX = 292;
    constexpr int contentW = 616;

    constexpr float minHz = 20.0f;
    constexpr float maxHz = 20000.0f;

    juce::String grText (float red)
    {
        return red < 0.05f ? juce::String ("0.0 dB") : "-" + juce::String (red, 1) + " dB";
    }

    juce::Colour bandColour (int b)
    {
        return b == 0 ? mzui::violet : (b == 1 ? mzui::blue : mzui::teal);
    }

    void drawCaption (juce::Graphics& g, const juce::String& text, juce::Colour c, int x, int y, int w)
    {
        if (grimoire::on())
        {
            grimoire::heading (g, text.toLowerCase(), (float) x, (float) y, (float) w, c);
            return;
        }
        g.setColour (c);
        g.fillEllipse ((float) x, (float) y + 4.0f, 5.0f, 5.0f);

        g.setColour (mzui::dim);
        const auto font = mzui::sans (9.0f, true).withExtraKerningFactor (0.12f);
        g.setFont (font);
        g.drawText (text, x + 10, y, 140, 13, juce::Justification::centredLeft, false);

        const int tw = (int) juce::GlyphArrangement::getStringWidth (font, text) + 18;
        g.setColour (mzui::border);
        g.fillRect ((float) (x + 10 + tw), (float) y + 6.0f, (float) juce::jmax (0, w - tw - 14), 1.0f);
    }
}

//==============================================================================
MzSpectrumView::MzSpectrumView (MatterizeAudioProcessor& p) : proc (p)
{
    inCols.fill (-120.0f);
    outCols.fill (-120.0f);
    grShown.fill (0.0f);
    startTimerHz (30);
}

juce::Rectangle<float> MzSpectrumView::plotArea() const
{
    return getLocalBounds().toFloat().withTrimmedLeft (12.0f).withTrimmedRight (12.0f)
                                     .withTrimmedTop (44.0f).withTrimmedBottom (24.0f);
}

float MzSpectrumView::xForFreq (float f) const
{
    const auto a = plotArea();
    return a.getX() + a.getWidth() * std::log (f / minHz) / std::log (maxHz / minHz);
}

float MzSpectrumView::freqForX (float x) const
{
    const auto a = plotArea();
    const float t = juce::jlimit (0.0f, 1.0f, (x - a.getX()) / a.getWidth());
    return minHz * std::pow (maxHz / minHz, t);
}

juce::RangedAudioParameter* MzSpectrumView::paramForHandle (int h) const
{
    return proc.apvts.getParameter (mz::kParams[h == 1 ? mz::pXover1 : mz::pXover2].id);
}

int MzSpectrumView::handleAt (float x) const
{
    const float f1 = proc.apvts.getRawParameterValue (mz::kParams[mz::pXover1].id)->load();
    const float f2 = proc.apvts.getRawParameterValue (mz::kParams[mz::pXover2].id)->load();
    const float d1 = std::abs (x - xForFreq (f1));
    const float d2 = std::abs (x - xForFreq (f2));
    if (d1 < 10.0f && d1 <= d2) return 1;
    if (d2 < 10.0f) return 2;
    return 0;
}

void MzSpectrumView::analyse (bool output, std::array<float, maxCols>& dest)
{
    proc.copyRecent (output, fftData.data(), fftSize);
    window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
    std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
    fft.performFrequencyOnlyForwardTransform (fftData.data());

    const float sr = (float) proc.getSampleRateForDisplay();
    const float binPerHz = (float) fftSize / sr;
    const int maxBin = fftSize / 2 - 1;

    for (int c = 0; c < numCols; ++c)
    {
        const float fLo = minHz * std::pow (maxHz / minHz, (float) c / (float) numCols);
        const float fHi = minHz * std::pow (maxHz / minHz, (float) (c + 1) / (float) numCols);
        const float bLo = fLo * binPerHz, bHi = fHi * binPerHz;
        const int i0 = (int) std::floor (bLo), i1 = (int) std::ceil (bHi);

        float m = 0.0f;
        if (i1 <= i0 + 1)
        {
            const float pos = 0.5f * (bLo + bHi);
            const int i = juce::jlimit (0, maxBin - 1, (int) pos);
            const float fr = pos - (float) i;
            m = fftData[(size_t) i] * (1.0f - fr) + fftData[(size_t) (i + 1)] * fr;
        }
        else
        {
            for (int i = juce::jmax (0, i0); i <= juce::jmin (i1, maxBin); ++i)
                m = juce::jmax (m, fftData[(size_t) i]);
        }

        const float fc = std::sqrt (fLo * fHi);
        const float db = 20.0f * std::log10 (m / (0.25f * (float) fftSize) + 1.0e-9f)
                         + 3.0f * std::log2 (fc / 1000.0f);

        float& shown = dest[(size_t) c];
        shown += (db - shown) * (db > shown ? 0.55f : 0.14f);
    }
}

void MzSpectrumView::timerCallback()
{
    numCols = juce::jlimit (16, maxCols, (int) (plotArea().getWidth() / 2.0f));

    analyse (false, inCols);
    analyse (true, outCols);

    for (int b = 0; b < 4; ++b)
    {
        const float g = juce::jmax (proc.getBandGain (b), 0.0001f);
        const float redDb = -20.0f * std::log10 (g);
        float& s = grShown[(size_t) b];
        s = redDb > s ? redDb : s * 0.9f + redDb * 0.1f;
    }

    repaint();
}

void MzSpectrumView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto plot = plotArea();
   #ifdef GRIMOIRE_LIGHT
    const bool lightSkin = grimoire::on();   // the light skin keeps the analyser a dark plate
   #else
    const bool lightSkin = false;
   #endif
    const auto scText = lightSkin ? juce::Colour (0xfff3e7cc) : mzui::text, scDim = lightSkin ? juce::Colour (0xffb8a58a) : mzui::dim;

    g.setGradientFill (juce::ColourGradient (mzui::navyTop, b.getX(), b.getY(),
                                             lightSkin ? juce::Colour (0xff120d0c) : mzui::navyBot, b.getRight(), b.getBottom(), false));
    grimoire::fillBox (g, b, 12.0f);

    juce::Path clipPath;
    clipPath.addRoundedRectangle (b, 12.0f);
    g.saveState();
    g.reduceClipRegion (clipPath);

    const float f1 = proc.apvts.getRawParameterValue (mz::kParams[mz::pXover1].id)->load();
    const float f2 = proc.apvts.getRawParameterValue (mz::kParams[mz::pXover2].id)->load();
    const float xA = xForFreq (f1), xB = xForFreq (f2);
    const float xs[4] = { plot.getX(), xA, xB, plot.getRight() };

    // Band tints
    for (int i = 0; i < 3; ++i)
    {
        g.setColour (bandColour (i).withAlpha (0.075f));
        g.fillRect (xs[i], b.getY(), xs[i + 1] - xs[i], b.getHeight());
    }

    // Grid
    const float gridF[] = { 30, 50, 100, 200, 300, 500, 1000, 2000, 3000, 5000, 10000 };
    for (float f : gridF)
    {
        const float x = xForFreq (f);
        g.setColour (juce::Colours::white.withAlpha ((f == 100 || f == 1000 || f == 10000) ? 0.09f : 0.04f));
        g.drawLine (x, plot.getY(), x, plot.getBottom(), 1.0f);
    }
    for (int i = 0; i <= 4; ++i)
    {
        const float y = plot.getY() + plot.getHeight() * (float) i / 4.0f;
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.drawLine (plot.getX(), y, plot.getRight(), y, 1.0f);
    }

    g.setFont (mzui::sans (9.0f, true));
    g.setColour (scDim.withAlpha (0.8f));
    const struct { float f; const char* t; } marks[] = { { 100, "100" }, { 1000, "1k" }, { 10000, "10k" } };
    for (auto& m : marks)
        g.drawText (m.t, juce::Rectangle<float> (xForFreq (m.f) - 20.0f, b.getBottom() - 16.0f, 40.0f, 12.0f),
                    juce::Justification::centred, false);

    // Spectra
    if (numCols > 1)
    {
        auto colY = [&] (float db)
        {
            return plot.getBottom() - juce::jlimit (0.0f, 1.0f, (db + 100.0f) / 92.0f) * plot.getHeight();
        };
        auto colX = [&] (int c)
        {
            return plot.getX() + plot.getWidth() * ((float) c + 0.5f) / (float) numCols;
        };

        auto buildLine = [&] (const std::array<float, maxCols>& cols, juce::Path& p)
        {
            p.startNewSubPath (colX (0), colY (cols[0]));
            for (int c = 1; c < numCols; ++c)
                p.lineTo (colX (c), colY (cols[(size_t) c]));
        };

        juce::Path inLine, outLine;
        buildLine (inCols, inLine);
        buildLine (outCols, outLine);

        juce::Path inFill (inLine);
        inFill.lineTo (colX (numCols - 1), plot.getBottom());
        inFill.lineTo (colX (0), plot.getBottom());
        inFill.closeSubPath();
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillPath (inFill);
        g.setColour (juce::Colours::white.withAlpha (0.20f));
        g.strokePath (inLine, juce::PathStrokeType (1.0f));

        juce::Path outFill (outLine);
        outFill.lineTo (colX (numCols - 1), plot.getBottom());
        outFill.lineTo (colX (0), plot.getBottom());
        outFill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (mzui::ice.withAlpha (0.34f), 0.0f, plot.getY(),
                                                 mzui::ice.withAlpha (0.02f), 0.0f, plot.getBottom(), false));
        g.fillPath (outFill);
        g.setColour (mzui::ice);
        g.strokePath (outLine, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved));
    }

    // Per-band gain reduction (hangs from the right of each band)
    for (int i = 0; i < 3; ++i)
    {
        const float x0 = xs[i] + 10.0f, x1 = xs[i + 1] - 10.0f;
        if (x1 - x0 < 24.0f)
            continue;

        const float red = grShown[(size_t) i];
        const float frac = juce::jlimit (0.0f, 1.0f, red / 36.0f);

        g.setColour (juce::Colours::black.withAlpha (0.28f));
        grimoire::fillBox (g, x0, 14.0f, x1 - x0, 4.0f, 2.0f);
        g.setColour (bandColour (i));
        grimoire::fillBox (g, x1 - (x1 - x0) * frac, 14.0f, (x1 - x0) * frac, 4.0f, 2.0f);

        g.setColour (bandColour (i).brighter (0.2f));
        g.setFont (mzui::sans (9.0f, true));
        const juce::String name = i == 0 ? "LOW" : (i == 1 ? "MID" : "HIGH");
        g.drawText (name + "  " + grText (red),
                    juce::Rectangle<float> (x0, 21.0f, x1 - x0, 12.0f), juce::Justification::centredLeft, false);
    }

    // Crossover handles
    for (int h = 1; h <= 2; ++h)
    {
        const float x = h == 1 ? xA : xB;
        const float hz = h == 1 ? f1 : f2;
        const bool active = dragging == h;

        g.setColour (juce::Colours::white.withAlpha (active ? 0.55f : 0.30f));
        g.drawLine (x, plot.getY() - 4.0f, x, plot.getBottom(), 1.2f);

        const float gy = plot.getBottom() - 34.0f;
        g.setColour (mzui::gripFill);
        g.fillEllipse (x - 7.0f, gy - 7.0f, 14.0f, 14.0f);
        g.setColour (active ? mzui::ice : juce::Colours::white.withAlpha (0.75f));
        g.drawEllipse (x - 7.0f, gy - 7.0f, 14.0f, 14.0f, 1.4f);
        g.drawLine (x - 2.0f, gy - 2.5f, x - 2.0f, gy + 2.5f, 1.0f);
        g.drawLine (x + 2.0f, gy - 2.5f, x + 2.0f, gy + 2.5f, 1.0f);

        g.setColour (scText);
        g.setFont (mzui::sans (10.0f, true));
        g.drawText (mzui::formatValue (h == 1 ? mz::pXover1 : mz::pXover2, hz),
                    juce::Rectangle<float> (x - 34.0f, gy - 26.0f, 68.0f, 14.0f), juce::Justification::centred, false);
    }

    // Limiter readout
    g.setColour (scDim);
    g.setFont (mzui::sans (9.0f, true));
    g.drawText ("LIMITER  " + grText (grShown[3]),
                juce::Rectangle<float> (b.getX() + 14.0f, b.getBottom() - 16.0f, 140.0f, 12.0f),
                juce::Justification::centredLeft, false);

    g.restoreState();

    g.setColour (mzui::border);
    grimoire::drawBox (g, b.reduced (0.5f), 12.0f, 1.0f);
}

void MzSpectrumView::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (handleAt ((float) e.x) != 0 ? juce::MouseCursor::LeftRightResizeCursor
                                                 : juce::MouseCursor::NormalCursor);
}

void MzSpectrumView::mouseDown (const juce::MouseEvent& e)
{
    dragging = handleAt ((float) e.x);
    if (dragging != 0)
        paramForHandle (dragging)->beginChangeGesture();
}

void MzSpectrumView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging == 0)
        return;

    auto* p = paramForHandle (dragging);
    p->setValueNotifyingHost (p->convertTo0to1 (freqForX ((float) e.x)));
}

void MzSpectrumView::mouseUp (const juce::MouseEvent&)
{
    if (dragging != 0)
    {
        paramForHandle (dragging)->endChangeGesture();
        dragging = 0;
    }
}

void MzSpectrumView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int h = handleAt ((float) e.x);
    if (h == 0)
        return;

    auto* p = paramForHandle (h);
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->getDefaultValue());
    p->endChangeGesture();
}

//==============================================================================
MzKnob* MatterizeAudioProcessorEditor::addKnob (int paramIndex, const juce::String& label,
                                                const juce::Colour& accent, MzKnob::Look look, float dia)
{
    auto k = std::make_unique<MzKnob> (label, paramIndex, accent, look, dia);
    addAndMakeVisible (*k);

    auto* param = proc.apvts.getParameter (mz::kParams[paramIndex].id);
    sliderAtts.push_back (std::make_unique<juce::SliderParameterAttachment> (*param, *k, nullptr));
    k->setDoubleClickReturnValue (true, mz::kParams[paramIndex].def);

    auto* raw = k.get();
    knobFor[(size_t) paramIndex] = raw;
    knobs.push_back (std::move (k));
    return raw;
}

MatterizeAudioProcessorEditor::MatterizeAudioProcessorEditor (MatterizeAudioProcessor& p)
    : proc (p), display (p), undo (*this, p.editorState, p.presetParams())
{
    undoButton.onClick = [this] { undo.step (true); };
    redoButton.onClick = [this] { undo.step (false); };
    undoButton.setTooltip ("Undo (Ctrl/Cmd + Z)");
    redoButton.setTooltip ("Redo (Ctrl/Cmd + Shift + Z)");
    undo.ignore (&undoButton); undo.ignore (&redoButton);
    addAndMakeVisible (undoButton);
    addAndMakeVisible (redoButton);
    licenseButton.onClick = [this]
    {
        sk::lic::showDialog (*this, "Matterize", [this] (const juce::String& k) { return proc.gate.activateKey (k); },
                             [this] { licenseButton.setVisible (false); });
    };
    licenseButton.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
    proc.gate.recheck();
    licenseButton.setVisible (! proc.gate.isOk());
    addChildComponent (licenseButton);
    addChildComponent (storeLink);
    storeLink.setVisible (juce::String (sk::extra::storeUrl()).isNotEmpty());
    setWantsKeyboardFocus (true);
    mzui::applyStyle();
    lnf.refresh();
    setLookAndFeel (&lnf);
    addAndMakeVisible (styleSwitch);

    using L = MzKnob::Look;
    const juce::Colour& paleBlue = mzui::lightAccent;

    // Left panel
    addKnob (mz::pMatter, "MATTER", paleBlue, L::light, 88.0f);
    addKnob (mz::pPush,   "PUSH",   paleBlue, L::light, 88.0f);
    addKnob (mz::pMix,    "DRY / WET", paleBlue, L::light, 88.0f);

    addAndMakeVisible (ceilingSlider);
    ceilingAtt = std::make_unique<juce::SliderParameterAttachment> (*proc.apvts.getParameter (mz::kParams[mz::pCeiling].id),
                                                                    ceilingSlider, nullptr);
    ceilingSlider.setDoubleClickReturnValue (true, mz::kParams[mz::pCeiling].def);

    // Band controls
    addKnob (mz::pLowSq,   "SQUASH", mzui::violet, L::dark, 34.0f);
    addKnob (mz::pLowLvl,  "LEVEL",  mzui::violet, L::dark, 34.0f);
    addKnob (mz::pMidSq,   "SQUASH", mzui::blue,   L::dark, 34.0f);
    addKnob (mz::pMidLvl,  "LEVEL",  mzui::blue,   L::dark, 34.0f);
    addKnob (mz::pHighSq,  "SQUASH", mzui::teal,   L::dark, 34.0f);
    addKnob (mz::pHighLvl, "LEVEL",  mzui::teal,   L::dark, 34.0f);

    // Signal chain
    addKnob (mz::pSquash,     "SQUASH",  mzui::blue,   L::dark, 50.0f);
    addKnob (mz::pAttack,     "ATTACK",  mzui::blue,   L::dark, 50.0f);
    addKnob (mz::pRelease,    "RELEASE", mzui::blue,   L::dark, 50.0f);
    addKnob (mz::pPunch,      "PUNCH",   mzui::teal,   L::dark, 50.0f);
    addKnob (mz::pTail,       "TAIL",    mzui::teal,   L::dark, 50.0f);
    addKnob (mz::pCrunch,     "CRUNCH",  mzui::amber,  L::dark, 50.0f);
    addKnob (mz::pDrive,      "DRIVE",   mzui::amber,  L::dark, 50.0f);
    addKnob (mz::pBody,       "BODY BOOM", mzui::violet, L::dark, 50.0f);
    addKnob (mz::pBodyFreq,   "FREQ",    mzui::violet, L::dark, 50.0f);
    addKnob (mz::pBodySweep,  "SWEEP",   mzui::violet, L::dark, 50.0f);
    addKnob (mz::pSub,        "SUB",     mzui::violet, L::dark, 50.0f);
    addKnob (mz::pClip,       "CLIP",    mzui::amber,  L::dark, 50.0f);
    addKnob (mz::pTame,       "HIGH TAME", mzui::amber, L::dark, 50.0f);

    addAndMakeVisible (display);
    addAndMakeVisible (presetBar);
    helpButton.accent = [] { return mzui::ice; };
    helpButton.ink    = [] { return mzui::text; };
    helpButton.edge   = [] { return mzui::border; };
    helpButton.fill   = [] { return mzui::navyMid; };
    addAndMakeVisible (helpButton);
    addAndMakeVisible (bypassButton);
    addedButton.setClickingTogglesState (true);
    addedButton.setTooltip ("Added Only: hear only what Matterize adds (Body, Sub, and the dirt from Drive, Crunch and Clip), without your original. Squash, Punch and Tail change your original, so they add nothing here. Turn it off before you export.");
    addAndMakeVisible (addedButton);
    addedAtt = std::make_unique<juce::ButtonParameterAttachment> (*proc.apvts.getParameter ("added"), addedButton, nullptr);

    matchButton.setClickingTogglesState (true);
    matchButton.setTooltip ("Match Loudness: hold the output at the loudness of your original (turned down only, never up, so it cannot pass the ceiling), so you can judge the sound and not the level. Push is no use while it is on. Switch it off to hear the real level.");
    addAndMakeVisible (matchButton);
    matchAtt = std::make_unique<juce::ButtonParameterAttachment> (*proc.apvts.getParameter ("match"), matchButton, nullptr);

    bypassAtt = std::make_unique<juce::ButtonParameterAttachment> (*proc.apvts.getParameter ("bypass"), bypassButton, nullptr);

    presetBar.onSelect = [this] (int i)
    {
        proc.applyPreset (i);
        presetBar.setState (i, false);
    };
    presetBar.setState (proc.getPresetIndex(), proc.presetIsEdited());
    presetBar.addExtraItems = [this] (juce::PopupMenu& m) { sk::extra::addUserPresetItems (m, proc.userPresets, proc.editorState.userPreset, 1000); };
    presetBar.onExtra = [this] (int r)
    {
        sk::extra::handleMenu (r, 1000, *this, proc.userPresets, proc.presetParams(), proc.editorState.userPreset,
                               [this] { presetBar.overrideName = proc.editorState.userPreset; presetBar.repaint(); });
    };
    presetBar.overrideName = proc.editorState.userPreset;
    presetBar.setTooltip ("Click for the list (and your own presets); the arrows step through.");
    for (int i = 0; i < mz::kNumParams; ++i)
        if (auto* k = knobFor[(size_t) i]) k->setTooltip (MatterizeAudioProcessor::paramHelp (mz::kParams[i].id));
    ceilingSlider.setTooltip (MatterizeAudioProcessor::paramHelp ("ceiling"));

    setSize (kW, kH);   // last: resized() needs every knob to exist
    sk::motion::finishEditor (*this, ambient, "Matterize");   // ambient layer + shift = fine on every slider
    startTimerHz (10);
}

MatterizeAudioProcessorEditor::~MatterizeAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MatterizeAudioProcessorEditor::timerCallback()
{
    presetBar.setState (proc.getPresetIndex(), proc.presetIsEdited());
    if (presetBar.overrideName != proc.editorState.userPreset) { presetBar.overrideName = proc.editorState.userPreset; presetBar.repaint(); }
    undo.tick();
    {
        // the MATCH button shows how far Match Loudness is turning the output down
        const juce::String t = matchButton.getToggleState() && proc.getMatchGainDb() < -0.05f ? "MATCH " + juce::String (proc.getMatchGainDb(), 1) : juce::String ("MATCH");
        if (matchButton.getButtonText() != t) matchButton.setButtonText (t);
    }
    {
        // where the settings add no sound, Added Only is silent: the key says so
        float v[mz::kNumParams];
        for (int i = 0; i < mz::kNumParams; ++i) v[i] = proc.apvts.getRawParameterValue (mz::kParams[i].id)->load();
        const bool adds = mz::addsSound (v);
        const juce::String t (adds ? "ADDED ONLY" : "NOTHING ADDED");
        if (addedButton.getButtonText() != t) { addedButton.setButtonText (t); addedButton.setAlpha (adds ? 1.0f : 0.42f); }
    }
    undoButton.setEnabled (undo.canUndo());
    redoButton.setEnabled (undo.canRedo());

    // Show which knobs currently have no effect, and why
    auto value = [this] (int i) { return proc.apvts.getRawParameterValue (mz::kParams[i].id)->load(); };
    const bool matterOff = value (mz::pMatter) < 0.5f;
    const bool squashOff = matterOff || value (mz::pSquash) < 0.5f;
    const juce::String needSquash = matterOff ? "MATTER is 0" : "SQUASH is 0";

    for (int i : { mz::pLowSq, mz::pMidSq, mz::pHighSq, mz::pAttack, mz::pRelease })
        if (auto* k = knobFor[(size_t) i]) k->setInactive (squashOff, needSquash);

    for (int i : { mz::pSquash, mz::pPunch, mz::pTail, mz::pCrunch, mz::pDrive, mz::pBody, mz::pSub })
        if (auto* k = knobFor[(size_t) i]) k->setInactive (matterOff, "MATTER is 0");

    const bool bodyOff = matterOff || value (mz::pBody) < 0.5f;
    for (int i : { mz::pBodyFreq, mz::pBodySweep })
        if (auto* k = knobFor[(size_t) i]) k->setInactive (bodyOff, matterOff ? "MATTER is 0" : "BODY is 0");
}

void MatterizeAudioProcessorEditor::resized()
{
    ambient.setBounds (getLocalBounds());
    auto put = [this] (int pi, int x, int y, int w, int h) { knobFor[(size_t) pi]->setBounds (x, y, w, h); };

    // Left panel: three big knobs and the ceiling slider
    const int bigX = leftPanel.getX() + (leftPanel.getWidth() - 160) / 2;
    put (mz::pMatter, bigX, 80,  160, 150);
    put (mz::pPush,   bigX, 236, 160, 150);
    put (mz::pMix,    bigX, 392, 160, 150);
    ceilingSlider.setBounds (leftPanel.getX() + 30, 560, leftPanel.getWidth() - 60, 44);

    // Right panel header
    bypassButton.setBounds (contentX, 24, 112, 32);
    addedButton.setBounds (contentX, kH - 32, 128, 22);
    matchButton.setBounds (contentX + 136, kH - 32, 96, 22);
    presetBar.setBounds (contentX + contentW - 196, 24, 196, 32);   // (66 px narrower: the licence button needs a place of its own in this header)
    helpButton.setBounds (presetBar.getX() - 4 - 26, 27, 26, 26);
    redoButton.setBounds (helpButton.getX() - 6 - 28, 26, 28, 28);
    undoButton.setBounds (redoButton.getX() - 4 - 28, 26, 28, 28);
    licenseButton.setBounds (undoButton.getX() - 6 - 80, 28, 80, 24);   // (was 130 wide and ran 64 px under the style switch)
    storeLink.setBounds (kW - 16 - 240, kH - 26, 240, 18);
    styleSwitch.setBounds (contentX + 118, 28, 116, 24);

    display.setBounds (contentX, 66, contentW, 196);

    // Band rows: two small knobs under each third
    const int colW = contentW / 3;
    const int bandKnobW = colW / 2;
    const int bandY = 288;
    const int bandIds[3][2] = { { mz::pLowSq, mz::pLowLvl }, { mz::pMidSq, mz::pMidLvl }, { mz::pHighSq, mz::pHighLvl } };
    for (int c = 0; c < 3; ++c)
        for (int k = 0; k < 2; ++k)
            put (bandIds[c][k], contentX + c * colW + k * bandKnobW, bandY, bandKnobW, 84);

    // Chain row 1: 7 cells
    const int cell1 = contentW / 7;
    const int row1[7] = { mz::pSquash, mz::pAttack, mz::pRelease, mz::pPunch, mz::pTail, mz::pCrunch, mz::pDrive };
    for (int i = 0; i < 7; ++i)
        put (row1[i], contentX + i * cell1, 396, cell1, 100);

    // Chain row 2: 6 cells
    const int cell2 = contentW / 6;
    const int row2[6] = { mz::pBody, mz::pBodyFreq, mz::pBodySweep, mz::pSub, mz::pClip, mz::pTame };
    for (int i = 0; i < 6; ++i)
        put (row2[i], contentX + i * cell2, 516, cell2, 100);
}

void MatterizeAudioProcessorEditor::styleChanged()
{
    mzui::applyStyle();
    lnf.refresh();
    repaint();
    for (auto* c : getChildren())
        c->repaint();
}

void MatterizeAudioProcessorEditor::paint (juce::Graphics& g)
{
    if (grimoire::on())
    {
        paintGrimoire (g);
        return;
    }

    g.fillAll (mzui::frame);
    grimoire::backdropWash (g, getLocalBounds().toFloat());   // (Slate: the accent deepens toward the foot)

    // Left light panel
    {
        const auto r = leftPanel.toFloat();
        juce::Path p;
        p.addRoundedRectangle (r, 18.0f);
        g.setGradientFill (juce::ColourGradient (mzui::lightTop, r.getX(), r.getY(),
                                                 mzui::lightBot, r.getX(), r.getBottom(), false));
        g.fillPath (p);

        // Logo glyph: three bars being squashed
        const float gx = (float) leftPanel.getX() + 26.0f, gy = (float) leftPanel.getY() + 26.0f;
        g.setColour (mzui::lightText);
        grimoire::fillBox (g, gx, gy, 22.0f, 3.5f, 1.7f);
        grimoire::fillBox (g, gx + 3.0f, gy + 7.0f, 16.0f, 3.5f, 1.7f);
        g.setColour (mzui::lightAccent);
        grimoire::fillBox (g, gx + 6.0f, gy + 14.0f, 10.0f, 3.5f, 1.7f);
        brand::mark (brand::logo, { gx - 4.0f, gy - 4.0f, 30.0f, 28.0f });   // the logo is a link to the website

        g.setColour (mzui::lightText);
        g.setFont (mzui::sans (15.0f, true).withExtraKerningFactor (0.14f));
        g.drawText ("MATTERIZE", leftPanel.getX() + 58, leftPanel.getY() + 22, 170, 22, juce::Justification::centredLeft, false);
        g.setColour (mzui::lightDim);
        g.setFont (mzui::sans (9.0f, true).withExtraKerningFactor (0.12f));
        g.drawFittedText ("PUNCH  /  CRUNCH  /  SUB", leftPanel.getX() + 58, leftPanel.getY() + 42, 184, 14,
                          juce::Justification::centredLeft, 1, 0.8f);   // larger text: fitted, not clipped
    }

    // Right panel
    {
        const auto r = rightPanel.toFloat();
        juce::Path p;
        p.addRoundedRectangle (r, 18.0f);
        g.setGradientFill (juce::ColourGradient (mzui::navyTop, r.getX(), r.getY(),
                                                 mzui::navyBot, r.getRight(), r.getBottom(), false));
        g.fillPath (p);
        g.setColour (mzui::border);
        grimoire::drawBox (g, r.reduced (0.5f), 18.0f, 1.0f);
    }

    // Section captions
    const int colW = contentW / 3;
    drawCaption (g, "LOW BAND",  mzui::violet, contentX + 0 * colW, 272, colW - 10);
    drawCaption (g, "MID BAND",  mzui::blue,   contentX + 1 * colW, 272, colW - 10);
    drawCaption (g, "HIGH BAND", mzui::teal,   contentX + 2 * colW, 272, colW - 10);

    const int cell1 = contentW / 7;
    drawCaption (g, "COMPRESS",   mzui::blue,  contentX + 0 * cell1, 380, cell1 * 3 - 10);
    drawCaption (g, "TRANSIENTS", mzui::teal,  contentX + 3 * cell1, 380, cell1 * 2 - 10);
    drawCaption (g, "GRIT",       mzui::amber, contentX + 5 * cell1, 380, cell1 * 2);

    const int cell2 = contentW / 6;
    drawCaption (g, "LOW END", mzui::violet, contentX + 0 * cell2, 500, cell2 * 4 - 10);
    drawCaption (g, "OUTPUT",  mzui::amber,  contentX + 4 * cell2, 500, cell2 * 2);

    grimoire::credit (g, juce::Rectangle<float> ((float) contentX + 208.0f, (float) kH - 26.0f, (float) (kW - 16 - contentX - 208), 18.0f), mzui::dim,   // (clear of the DELTA and MATCH buttons)
                      juce::Justification::centred);
}

//==============================================================================
void MatterizeAudioProcessorEditor::paintGrimoire (juce::Graphics& g)
{
    namespace gc = grimoire::col;
    grimoire::background (g, getLocalBounds().toFloat());

    // Left page: the codex cover
    {
        const auto r = leftPanel.toFloat();
        grimoire::panel (g, r, 3.0f);
        grimoire::star (g, r.getX() + 30.0f, r.getY() + 27.0f, 7.0f, gc::ember);
        grimoire::title (g, "Matter", "ize", juce::Rectangle<float> (r.getX() + 46.0f, r.getY() + 10.0f, 190.0f, 34.0f), 28.0f);
        g.setColour (gc::muted);
        g.setFont (grimoire::italic (15.0f));
        g.drawFittedText ("punch, crunch and sub, summoned", juce::Rectangle<float> (r.getX() + 22.0f, r.getY() + 41.0f, 214.0f, 20.0f).toNearestInt(),
                          juce::Justification::centredLeft, 1, 0.8f);   // larger text: fitted, not clipped
        grimoire::ornament (g, r.getX() + 20.0f, r.getRight() - 20.0f, r.getBottom() - 92.0f);
    }

    // Right page
    grimoire::panel (g, rightPanel.toFloat(), 3.0f);

    const int colW = contentW / 3;
    drawCaption (g, "LOW BAND",  mzui::violet, contentX + 0 * colW, 272, colW - 10);
    drawCaption (g, "MID BAND",  mzui::blue,   contentX + 1 * colW, 272, colW - 10);
    drawCaption (g, "HIGH BAND", mzui::teal,   contentX + 2 * colW, 272, colW - 10);

    const int cell1 = contentW / 7;
    drawCaption (g, "COMPRESS",   mzui::blue,  contentX + 0 * cell1, 380, cell1 * 3 - 10);
    drawCaption (g, "TRANSIENTS", mzui::teal,  contentX + 3 * cell1, 380, cell1 * 2 - 10);
    drawCaption (g, "GRIT",       mzui::amber, contentX + 5 * cell1, 380, cell1 * 2);

    const int cell2 = contentW / 6;
    drawCaption (g, "LOW END", mzui::violet, contentX + 0 * cell2, 500, cell2 * 4 - 10);
    drawCaption (g, "OUTPUT",  mzui::amber,  contentX + 4 * cell2, 500, cell2 * 2);

   #ifdef GRIMOIRE_LIGHT
    grimoire::lightFrame (g, getLocalBounds().toFloat());
   #endif
    grimoire::credit (g, juce::Rectangle<float> ((float) contentX + 208.0f, (float) kH - 26.0f, (float) (kW - 16 - contentX - 208), 18.0f), mzui::dim,   // (clear of the DELTA and MATCH buttons)
                      juce::Justification::centred);
}
