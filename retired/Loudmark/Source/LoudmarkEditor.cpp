#include "LoudmarkEditor.h"

namespace
{
    constexpr int kW = LoudmarkAudioProcessorEditor::designW;
    constexpr int kH = LoudmarkAudioProcessorEditor::designH;

    const juce::Rectangle<float> displayRect (14.0f, 84.0f, 544.0f, 318.0f);
    const juce::Rectangle<float> badgeRect   (570.0f, 84.0f, 316.0f, 76.0f);
    const juce::Rectangle<float> reasonRect  (570.0f, 166.0f, 316.0f, 70.0f);
    const juce::Rectangle<float> histRect    (570.0f, 244.0f, 316.0f, 158.0f);
    const juce::Rectangle<float> panelRect   (330.0f, 414.0f, 556.0f, 124.0f);

    constexpr float lufsLo = -60.0f, lufsHi = 0.0f;   // loudness bars
    constexpr float tpLo = -40.0f, tpHi = 0.0f;       // true-peak bar
    constexpr float lraHi = 20.0f;                    // LRA bar
    constexpr float grRange = 12.0f;                  // limiter GR bar
    constexpr float histLo = -50.0f, histHi = -5.0f;  // history graph range

    juce::Colour okColour()   { return fab::teal; }
    juce::Colour warnColour() { return fab::amber; }
    juce::Colour badColour()  { return grimoire::on() ? juce::Colour (0xffd0503f) : juce::Colour (0xffdc5a56); }

    float frac01 (float v, float lo, float hi) { return juce::jlimit (0.0f, 1.0f, (v - lo) / (hi - lo)); }

    juce::String dbStr (float v, int dp = 1)
    {
        return v <= -119.0f ? juce::String ("-inf") : juce::String (v, dp);
    }
    juce::String signedStr (float v) { return juce::String::formatted ("%+.1f", (double) v); }
    juce::String clockStr (double s)
    {
        const int t = (int) s;
        return juce::String::formatted ("%d:%02d", t / 60, t % 60);
    }
}

LoudmarkAudioProcessorEditor::LoudmarkAudioProcessorEditor (LoudmarkAudioProcessor& p)
    : proc (p),
      kTarget  ("TARGET",    " LUFS", 1, fab::blue),
      kCeiling ("CEILING",   " dBTP", 1, fab::amber),
      kTol     ("TOLERANCE", " LU",   1, fab::teal),
      modeSwitch (p.apvts, "mode", { "METER", "MATCH", "RIDE" }),
      sBypass  ("BYPASS", fab::amber)
{
    fab::applyStyle();
    setSize (kW, kH);
    setWantsKeyboardFocus (true);

    addAndMakeVisible (styleSwitch);
    addAndMakeVisible (specBar);
    addAndMakeVisible (modeSwitch);
    addAndMakeVisible (sBypass);
    addAndMakeVisible (kTarget);
    addAndMakeVisible (kCeiling);
    addAndMakeVisible (kTol);
    addAndMakeVisible (measureButton);
    addAndMakeVisible (resetButton);
    for (auto& t : tipMeters) addAndMakeVisible (t);
    addAndMakeVisible (tipBadge);
    addAndMakeVisible (tipHist);

    helpButton.accent = [] { return fab::blue; };
    helpButton.ink    = [] { return fab::text; };
    helpButton.edge   = [] { return fab::border; };
    helpButton.fill   = [] { return fab::bar; };
    addAndMakeVisible (helpButton);

    for (int i = 0; i < loudmark::kNumSpecs; ++i) specBar.names.add (loudmark::kSpecs[i].name);
    specBar.onSelect = [this] (int i)
    {
        if (auto* prm = proc.apvts.getParameter ("spec"))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i));
            prm->endChangeGesture();
        }
        specBar.setState (i, false);
    };
    specBar.setState ((int) proc.apvts.getRawParameterValue ("spec")->load(), false);

    auto& s = proc.apvts;
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "target", kTarget));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "ceiling", kCeiling));
    sliderAtts.push_back (std::make_unique<SliderAtt> (s, "tolerance", kTol));
    buttonAtts.push_back (std::make_unique<ButtonAtt> (s, "bypass", sBypass));
    kTarget.setDoubleClickReturnValue (true, -23.0);
    kCeiling.setDoubleClickReturnValue (true, -1.0);
    kTol.setDoubleClickReturnValue (true, 0.5);

    measureButton.big = true;
    measureButton.onClick = [this] { proc.toggleMeasure(); };
    resetButton.onClick = [this] { proc.resetMeters(); };

    const std::pair<juce::SettableTooltipClient*, const char*> helps[] = {
        { &kTarget, "target" }, { &kCeiling, "ceiling" }, { &kTol, "tolerance" }, { &modeSwitch, "mode" },
        { &sBypass, "bypass" }, { &specBar, "spec" }, { &measureButton, "measure" }, { &resetButton, "reset" },
        { &tipMeters[0], "momentary" }, { &tipMeters[1], "shortterm" }, { &tipMeters[2], "integrated" },
        { &tipMeters[3], "truepeak" }, { &tipMeters[4], "lra" }, { &tipMeters[5], "gr" },
        { &tipBadge, "badge" }, { &tipHist, "history" } };
    for (auto& h : helps) h.first->setTooltip (proc.paramHelp (h.second));

    sk::motion::finishEditor (*this, ambient, "Loudmark");   // ambient layer + shift = fine on every slider
    startTimerHz (30);
}

LoudmarkAudioProcessorEditor::~LoudmarkAudioProcessorEditor()
{
    stopTimer();
}

void LoudmarkAudioProcessorEditor::styleChanged()
{
    fab::applyStyle();
    repaint();
    for (auto* c : getChildren()) c->repaint();
}

void LoudmarkAudioProcessorEditor::resized()
{
    ambient.setBounds (getLocalBounds());
    specBar.setBounds (160, 7, 244, 26);
    helpButton.setBounds (408, 8, 24, 24);
    sBypass.setBounds (kW - 20 - 150, 8, 150, 24);
    styleSwitch.setBounds (kW - 20 - 150 - 16 - 140, 8, 140, 24);
    modeSwitch.setBounds (14, 50, 270, 26);

    const float colW = displayRect.getWidth() / 6.0f;
    for (int i = 0; i < 6; ++i)
        tipMeters[i].setBounds (displayRect.withX (displayRect.getX() + colW * (float) i).withWidth (colW).toNearestInt());
    tipBadge.setBounds (badgeRect.toNearestInt());
    tipHist.setBounds (histRect.toNearestInt());

    kTarget.setBounds (14, 416, 104, 120);
    kCeiling.setBounds (118, 416, 104, 120);
    kTol.setBounds (222, 416, 104, 120);

    measureButton.setBounds (676, 428, 198, 48);
    resetButton.setBounds (676, 500, 198, 28);
}

LoudmarkAudioProcessorEditor::Verdict LoudmarkAudioProcessorEditor::judge() const
{
    Verdict v;
    const auto& a = proc.apvts;
    const float target = a.getRawParameterValue ("target")->load();
    const float ceil = a.getRawParameterValue ("ceiling")->load();
    const float tol = a.getRawParameterValue ("tolerance")->load();

    if (ro.integrated <= -70.0f)
    {
        v.kind = Verdict::waiting;
        v.reasons.add (ro.measuring ? "Measuring: play the whole clip..." : "Waiting for signal (needs 400 ms above -70 LUFS).");
        return v;
    }
    if (ro.pass) { v.kind = Verdict::pass; v.reasons.add ("Loudness and true peak are inside the spec."); return v; }

    const float d = ro.integrated - target;
    const bool loudOff = std::abs (d) > tol + 1.0e-4f;
    const bool peakOver = ro.maxTruePeakDb > ceil + 1.0e-4f;
    if (loudOff)
        v.reasons.add (juce::String (std::abs (d), 1) + " LU too " + (d > 0 ? "loud" : "quiet") + " (integrated "
                       + juce::String (ro.integrated, 1) + " vs target " + juce::String (target, 1) + ", tolerance +/-" + juce::String (tol, 1) + ")");
    if (peakOver)
        v.reasons.add ("True peak " + juce::String (ro.maxTruePeakDb, 1) + " dBTP is " + juce::String (ro.maxTruePeakDb - ceil, 1)
                       + " dB over the " + juce::String (ceil, 1) + " ceiling");
    if (loudOff && d < 0 && proc.getMode() != loudmark::kModeMeter && grHeld < -0.5f)
        v.reasons.add ("Limiter-limited: peaks hit the ceiling (GR " + juce::String (grHeld, 1) + " dB), it can't get louder");
    if (v.reasons.isEmpty()) v.reasons.add ("Outside the spec.");

    v.kind = (peakOver || (loudOff && d > 0)) ? Verdict::over : Verdict::under;
    return v;
}

void LoudmarkAudioProcessorEditor::timerCallback()
{
    ro = proc.getReadout();

    // limiter GR hold: instant attack, ~12 dB/s release
    if (ro.limiterGrDb < grHeld) grHeld = ro.limiterGrDb;
    else grHeld = std::min (0.0f, grHeld + 0.4f);

    if (proc.getResetEpoch() != epoch)
    {
        epoch = proc.getResetEpoch(); histM.clear(); histS.clear(); grHeld = 0.0f;
        maxM = maxS = -120.0f; sumMPow = sumSPow = 0.0; nM = nS = 0;
    }
    if (ro.momentary > -70.0f) { maxM = juce::jmax (maxM, ro.momentary); sumMPow += std::pow (10.0, (ro.momentary + 0.691) / 10.0); ++nM; }
    if (ro.shortTerm > -70.0f) { maxS = juce::jmax (maxS, ro.shortTerm); sumSPow += std::pow (10.0, (ro.shortTerm + 0.691) / 10.0); ++nS; }
    if (++tick >= 15)
    {
        tick = 0;
        histM.push_back (ro.momentary);
        histS.push_back (ro.shortTerm);
        if ((int) histM.size() > histMax) { histM.erase (histM.begin()); histS.erase (histS.begin()); }
    }

    const int mode = proc.getMode();
    if (mode != shownMode)
    {
        shownMode = mode;
        measureButton.setVisible (mode == loudmark::kModeMatch);
    }
    const bool measuring = proc.isMeasuring();
    measureButton.setButtonText (measuring ? "STOP   " + clockStr (proc.getMeasureSeconds()) : "MEASURE");
    measureButton.accent = [measuring] { return measuring ? badColour() : (grimoire::on() ? grimoire::col::ember : fab::blue); };
    specBar.setState ((int) proc.apvts.getRawParameterValue ("spec")->load(), false);

    repaint();
}

void LoudmarkAudioProcessorEditor::drawColumn (juce::Graphics& g, juce::Rectangle<float> col, const juce::String& label,
                                               const juce::String& value, const juce::String& unit, float frac,
                                               juce::Colour barColour, float markFrac, float tolFrac, const juce::String& foot,
                                               float tickFrac, bool fromTop) const
{
    g.setColour (fab::dim);
    g.setFont (fab::caps (10.0f));
    fab::fitText (g, label, col.reduced (4.0f, 0.0f).withHeight (16.0f).translated (0.0f, 6.0f), juce::Justification::centred);
    g.setColour (fab::text);
    g.setFont (fab::sans (23.0f, true));
    g.drawText (value, col.withHeight (32.0f).translated (0.0f, 22.0f), juce::Justification::centred, false);
    g.setColour (fab::dim);
    g.setFont (fab::sans (10.0f));
    g.drawText (unit, col.withHeight (14.0f).translated (0.0f, 54.0f), juce::Justification::centred, false);

    const juce::Rectangle<float> bar (col.getCentreX() - 14.0f, col.getY() + 76.0f, 28.0f, col.getHeight() - 76.0f - 34.0f);
    g.setColour (fab::track);
    g.fillRoundedRectangle (bar, 3.0f);
    if (tolFrac > 0.0f && markFrac >= 0.0f)
    {
        const float y0 = bar.getBottom() - bar.getHeight() * juce::jmin (1.0f, markFrac + tolFrac);
        const float y1 = bar.getBottom() - bar.getHeight() * juce::jmax (0.0f, markFrac - tolFrac);
        g.setColour (okColour().withAlpha (0.22f));
        g.fillRect (bar.getX(), y0, bar.getWidth(), juce::jmax (1.0f, y1 - y0));
    }
    if (frac > 0.0f)
    {
        const float h = bar.getHeight() * frac;
        g.setColour (barColour);
        if (fromTop) g.fillRoundedRectangle (bar.withHeight (h), 3.0f);
        else g.fillRoundedRectangle (bar.withTop (bar.getBottom() - h), 3.0f);
    }
    if (tickFrac >= 0.0f)
    {
        const float y = bar.getBottom() - bar.getHeight() * tickFrac;
        g.setColour (fab::text);
        g.fillRect (bar.getX() - 3.0f, y - 1.0f, bar.getWidth() + 6.0f, 2.0f);
    }
    if (markFrac >= 0.0f)
    {
        const float y = bar.getBottom() - bar.getHeight() * markFrac;
        g.setColour (fab::text);
        g.fillRect (bar.getX() - 8.0f, y - 1.0f, bar.getWidth() + 16.0f, 2.0f);
        juce::Path tri;
        tri.addTriangle (bar.getX() - 12.0f, y - 4.0f, bar.getX() - 12.0f, y + 4.0f, bar.getX() - 8.0f, y);
        g.fillPath (tri);
    }
    g.setColour (fab::dim);
    g.setFont (fab::sans (10.0f));
    g.drawFittedText (foot, col.withTop (bar.getBottom() + 2.0f).withHeight (28.0f).toNearestInt(), juce::Justification::centred, 2);
}

void LoudmarkAudioProcessorEditor::drawHistory (juce::Graphics& g, juce::Rectangle<float> r) const
{
    g.setColour (fab::dim);
    g.setFont (fab::caps (10.0f));
    g.drawText ("LAST 2 MIN", r.withHeight (16.0f).reduced (8.0f, 0.0f).translated (0.0f, 4.0f), juce::Justification::centredLeft, false);

    const auto plot = r.reduced (10.0f, 0.0f).withTrimmedTop (24.0f).withTrimmedBottom (10.0f);
    auto yOf = [&] (float v) { return plot.getBottom() - plot.getHeight() * frac01 (v, histLo, histHi); };
    g.setColour (fab::faint);
    for (float v : { -40.0f, -30.0f, -20.0f, -10.0f })
    {
        g.drawHorizontalLine ((int) yOf (v), plot.getX(), plot.getRight());
        g.setColour (fab::dim.withAlpha (0.7f));
        g.setFont (fab::sans (9.0f));
        g.drawText (juce::String ((int) v), (int) plot.getX() + 1, (int) yOf (v) - 11, 24, 10, juce::Justification::left, false);
        g.setColour (fab::faint);
    }

    const float target = proc.apvts.getRawParameterValue ("target")->load();
    const float dash[] = { 4.0f, 3.0f };
    g.setColour (fab::text.withAlpha (0.8f));
    g.drawDashedLine (juce::Line<float> (plot.getX(), yOf (target), plot.getRight(), yOf (target)), dash, 2, 1.0f);

    auto trace = [&] (const std::vector<float>& h, juce::Colour c, float thick)
    {
        const int n = (int) h.size();
        if (n < 2) return;
        juce::Path p;
        for (int i = 0; i < n; ++i)
        {
            const float x = plot.getRight() - plot.getWidth() * (float) (n - 1 - i) / (float) (histMax - 1);
            const float y = yOf (h[(size_t) i]);
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (thick, juce::PathStrokeType::curved));
    };
    trace (histM, fab::dim.withAlpha (0.8f), 1.0f);
    trace (histS, grimoire::on() ? grimoire::col::ember : fab::blue, 2.0f);
}

void LoudmarkAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (fab::bg);
    grimoire::backdropWash (g, getLocalBounds().toFloat());   // (Slate: the accent deepens toward the foot)

    // ---------- top bar ----------
    if (grimoire::on())
    {
        grimoire::background (g, getLocalBounds().toFloat());
        g.setColour (fab::bar.withAlpha (0.6f));
        g.fillRect (0, 0, kW, 40);
        g.setColour (fab::border);
        g.fillRect (0, 40, kW, 1);
        grimoire::title (g, "Loud", "mark", juce::Rectangle<float> (20.0f, 2.0f, 140.0f, 38.0f), 22.0f);
    }
    else
    {
        g.setColour (fab::bar);
        g.fillRect (0, 0, kW, 40);
        g.setColour (fab::border);
        g.fillRect (0, 40, kW, 1);
        juce::AttributedString title;
        title.setJustification (juce::Justification::centredLeft);
        title.append ("LOUD", fab::sans (15.0f, true), fab::text);
        title.append ("MARK", fab::sans (15.0f, true), fab::blue);
        title.draw (g, juce::Rectangle<float> (20.0f, 0.0f, 130.0f, 40.0f));
    }

    const auto& a = proc.apvts;
    const float target = a.getRawParameterValue ("target")->load();
    const float ceil = a.getRawParameterValue ("ceiling")->load();
    const float tol = a.getRawParameterValue ("tolerance")->load();
    const int mode = proc.getMode();

    // ---------- spec line ----------
    g.setColour (fab::dim);
    g.setFont (fab::sans (12.0f, true));
    fab::fitText (g, "TARGET " + juce::String (target, 1) + " LUFS    CEILING " + juce::String (ceil, 1) + " dBTP    TOLERANCE +/-" + juce::String (tol, 1) + " LU",
                juce::Rectangle<float> (292.0f, 50.0f, 594.0f, 26.0f), juce::Justification::centredRight);

    // ---------- meters ----------
    g.setGradientFill (juce::ColourGradient (fab::displayTop, 0.0f, displayRect.getY(), fab::displayBot, 0.0f, displayRect.getBottom(), false));
    g.fillRoundedRectangle (displayRect, 10.0f);
    g.setColour (fab::border);
    g.drawRoundedRectangle (displayRect.reduced (0.5f), 10.0f, 1.0f);

    const float colW = displayRect.getWidth() / 6.0f;
    auto colRect = [&] (int i) { return displayRect.withX (displayRect.getX() + colW * (float) i).withWidth (colW); };
    const juce::Colour acc = grimoire::on() ? grimoire::col::ember : fab::blue;
    const float tM = frac01 (target, lufsLo, lufsHi), tT = frac01 (tol, 0.0f, lufsHi - lufsLo);
    const bool haveInt = ro.integrated > -70.0f;
    const juce::Colour intCol = ! haveInt ? fab::dim : (std::abs (ro.integrated - target) <= tol + 1.0e-4f ? okColour() : warnColour());
    const bool tpOver = ro.maxTruePeakDb > ceil + 1.0e-4f;
    const bool tpNow = ro.truePeakDb > ceil + 1.0e-4f;

    auto avgMax = [] (long n, double pw, float mx)
    {
        if (n <= 0) return juce::String ("AVG  --\nMAX  --");
        return "AVG " + juce::String ((float) (-0.691 + 10.0 * std::log10 (pw / (double) n)), 1) + "\nMAX " + juce::String (mx, 1);
    };
    drawColumn (g, colRect (0), "MOMENT.", dbStr (ro.momentary), "LUFS", frac01 (ro.momentary, lufsLo, lufsHi), acc, tM, 0.0f, avgMax (nM, sumMPow, maxM));
    drawColumn (g, colRect (1), "SHORT", dbStr (ro.shortTerm), "LUFS", frac01 (ro.shortTerm, lufsLo, lufsHi), acc, tM, 0.0f, avgMax (nS, sumSPow, maxS));
    drawColumn (g, colRect (2), "INTEGR.", dbStr (ro.integrated), "LUFS", haveInt ? frac01 (ro.integrated, lufsLo, lufsHi) : 0.0f,
                intCol, tM, tT, haveInt ? signedStr (ro.integrated - target) + " LU" : "");
    drawColumn (g, colRect (3), "TRUE PEAK", dbStr (ro.truePeakDb), "dBTP", frac01 (ro.truePeakDb, tpLo, tpHi),
                tpNow ? badColour() : acc, frac01 (ceil, tpLo, tpHi), 0.0f,
                "MAX " + dbStr (ro.maxTruePeakDb), ro.maxTruePeakDb > -119.0f ? frac01 (ro.maxTruePeakDb, tpLo, tpHi) : -1.0f);
    drawColumn (g, colRect (4), "LRA", juce::String (ro.lra, 1), "LU", frac01 (ro.lra, 0.0f, lraHi), fab::violet, -1.0f, 0.0f, "");
    drawColumn (g, colRect (5), "LIMITER GR", juce::String (grHeld, 1), "dB", frac01 (-grHeld, 0.0f, grRange), warnColour(), -1.0f, 0.0f,
                mode == loudmark::kModeMeter ? "off" : "", -1.0f, true);
    (void) tpOver;

    // ---------- verdict ----------
    const auto v = judge();
    juce::Colour vc = fab::dim;
    juce::String word = "WAITING";
    if (v.kind == Verdict::pass) { vc = okColour(); word = "PASS"; }
    else if (v.kind == Verdict::over) { vc = badColour(); word = "OVER"; }
    else if (v.kind == Verdict::under) { vc = warnColour(); word = "UNDER"; }
    g.setColour (vc.withAlpha (0.18f));
    g.fillRoundedRectangle (badgeRect, 10.0f);
    g.setColour (vc);
    g.drawRoundedRectangle (badgeRect.reduced (0.5f), 10.0f, 2.0f);
    g.setFont (fab::sans (v.kind == Verdict::waiting ? 28.0f : 44.0f, true));
    g.drawText (word, badgeRect, juce::Justification::centred, false);

    g.setColour (fab::text);
    g.setFont (fab::sans (11.5f));
    g.drawFittedText (v.reasons.joinIntoString ("\n"), reasonRect.reduced (4.0f, 0.0f).toNearestInt(), juce::Justification::topLeft, 5, 0.9f);

    // ---------- history ----------
    g.setGradientFill (juce::ColourGradient (fab::displayTop, 0.0f, histRect.getY(), fab::displayBot, 0.0f, histRect.getBottom(), false));
    g.fillRoundedRectangle (histRect, 10.0f);
    g.setColour (fab::border);
    g.drawRoundedRectangle (histRect.reduced (0.5f), 10.0f, 1.0f);
    drawHistory (g, histRect);

    // ---------- mode panel ----------
    g.setColour (fab::strip);
    g.fillRoundedRectangle (panelRect, 8.0f);
    g.setColour (fab::border);
    g.drawRoundedRectangle (panelRect.reduced (0.5f), 8.0f, 1.0f);

    g.setColour (acc);
    g.setFont (fab::caps (11.0f));
    g.drawText (mode == loudmark::kModeMatch ? "MATCH" : (mode == loudmark::kModeRide ? "RIDE" : "METER"),
                juce::Rectangle<float> (342.0f, 420.0f, 200.0f, 18.0f), juce::Justification::centredLeft, false);

    g.setColour (fab::text);
    g.setFont (fab::sans (11.5f));
    juce::String how;
    if (mode == loudmark::kModeMatch)
        how = "1. Press MEASURE, play the whole clip / mix\n2. Press STOP -> gain applied";
    else if (mode == loudmark::kModeRide)
        how = "A slow gain rider (up to 12 dB) steers toward the target; the limiter holds the ceiling.";
    else
        how = "Audio passes through untouched. Read the meters against the target.";
    g.drawFittedText (how, juce::Rectangle<int> (342, 440, 320, 44), juce::Justification::topLeft, 3, 0.9f);

    if (mode == loudmark::kModeMatch)
    {
        g.setColour (fab::dim);
        g.setFont (fab::sans (10.5f));
        juce::String st;
        if (ro.measuring) st = "Measuring input: " + dbStr (ro.measuredLufs) + " LUFS so far";
        else if (ro.measuredLufs > -70.0f) st = "Measured " + dbStr (ro.measuredLufs) + " LUFS, stored gain " + signedStr (ro.storedGainDb) + " dB";
        else st = "Nothing measured yet";
        fab::fitText (g, st, juce::Rectangle<float> (676.0f, 478.0f, 200.0f, 16.0f), juce::Justification::centred);
    }

    g.setColour (fab::dim);
    g.setFont (fab::caps (9.5f));
    g.drawText ("GAIN NEEDED", juce::Rectangle<float> (342.0f, 492.0f, 150.0f, 14.0f), juce::Justification::centredLeft, false);
    g.drawText ("APPLIED", juce::Rectangle<float> (502.0f, 492.0f, 150.0f, 14.0f), juce::Justification::centredLeft, false);
    g.setColour (fab::text);
    g.setFont (fab::sans (18.0f, true));
    g.drawText (haveInt ? signedStr (ro.gainNeededDb) + " dB" : "-- dB", juce::Rectangle<float> (342.0f, 507.0f, 150.0f, 26.0f), juce::Justification::centredLeft, false);
    g.drawText (signedStr (ro.appliedGainDb) + " dB", juce::Rectangle<float> (502.0f, 507.0f, 150.0f, 26.0f), juce::Justification::centredLeft, false);

    // the maker's credit and the version; a click opens the website
    grimoire::credit (g, juce::Rectangle<float> (14.0f, 551.0f, (float) kW - 28.0f, 15.0f), fab::dim.withAlpha (0.8f), juce::Justification::centred);
}
