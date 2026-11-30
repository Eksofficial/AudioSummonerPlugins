#include "ApothecaryTrackEditor.h"
#include <cmath>

using namespace apo;
using namespace apo::trk;

//==============================================================================
void apui::ModePicker::paint (juce::Graphics& g)
{
    fab::applyStyle();
    g.fillAll (fab::bg);
    grimoire::backdropWash (g, getLocalBounds().toFloat());   // (Slate: the accent deepens toward the foot)
    g.setColour (fab::bar); g.fillRect (0, 0, designW, 56);
    g.setColour (fab::border); g.fillRect (0, 56, designW, 1);
    g.setFont (fab::sans (17.0f, true)); g.setColour (fab::text);
    g.drawText ("APOTHECARY", juce::Rectangle<int> (24, 0, 300, 56), juce::Justification::centredLeft, false);
    g.setFont (fab::sans (14.0f, true)); g.setColour (fab::text);
    g.drawText ("How will you use this one?", juce::Rectangle<int> (30, 72, 640, 24), juce::Justification::centredLeft, false);
    g.setFont (fab::sans (10.5f, false)); g.setColour (fab::dim);
    g.drawText ("Each copy of Apothecary remembers its own choice. The MODE button in the header brings you back here.", juce::Rectangle<int> (30, 94, 650, 18), juce::Justification::centredLeft, false);

    const struct { const char* title; const char* kicker; const char* body[4]; juce::Colour col; } c[2] = {
        { "BUS", "a mix bus", { "The mix doctor for a bus or a master: mono to 7.1.", "Finds problems (mud, harshness, a thin centre, a clipped LFE),", "offers fixes, and holds a delivery spec: loudness, true peak,", "loudness range." }, fab::blue },
        { "TRACK", "one track", { "A doctor for one voice, hit or ambience: mono or stereo.", "You say what the track is, play a few seconds, press one button,", "and it sets the rumble filter, tone, de-ess, leveler and", "loudness for that role." }, fab::teal } };
    for (int i = 0; i < 2; ++i)
    {
        const auto r = card (i); const bool on = hover == i, cur = (current == (i == 0 ? ApothecaryAudioProcessor::modeBus : ApothecaryAudioProcessor::modeTrack));
        g.setColour (on ? fab::strip.brighter (0.06f) : fab::strip); g.fillRoundedRectangle (r, 10.0f);
        g.setColour (on ? c[i].col : (cur ? c[i].col.withAlpha (0.6f) : fab::border)); g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, on ? 2.0f : 1.0f);
        g.setColour (c[i].col); g.setFont (fab::sans (22.0f, true));
        g.drawText (c[i].title, r.withTrimmedTop (16.0f).withHeight (32.0f).reduced (20.0f, 0.0f), juce::Justification::centredLeft, false);
        g.setColour (fab::dim); g.setFont (fab::caps (9.0f));
        g.drawText (juce::String (c[i].kicker).toUpperCase() + (cur ? "   (now)" : ""), r.withTrimmedTop (50.0f).withHeight (16.0f).reduced (20.0f, 0.0f), juce::Justification::centredLeft, false);
        g.setColour (fab::text); g.setFont (fab::sans (10.5f, false));
        {
            juce::String all; for (int k = 0; k < 4; ++k) all += juce::String (k ? " " : "") + c[i].body[k];   // one paragraph, wrapped to the card
            g.drawFittedText (all, juce::Rectangle<float> (r.getX() + 20.0f, r.getY() + 78.0f, r.getWidth() - 40.0f, 84.0f).toNearestInt(), juce::Justification::topLeft, 5, 1.0f);
        }
    }
}

//==============================================================================
namespace
{
    const char* const kTrackBandLabels[kBands] = { "31", "63", "125", "250", "500", "1k", "2k", "4k", "8k" };
}

ApTrackEditor::ApTrackEditor (ApothecaryAudioProcessor& p, std::function<void()> onMode)
    : proc (p),
      roleMenu (p.apvts, kTrackParams[tRole].id, juce::StringArray::fromTokens (kRoleChoices, "|", "")),
      sBypass ("BYPASS", fab::amber), sHold ("HOLD LOUDNESS", fab::blue),
      undo (*this, p.editorState, p.undoSet)
{
    fab::applyStyle();
    setWantsKeyboardFocus (true);
    addAndMakeVisible (roleMenu);
    roleMenu.setTooltip (kTrackParams[tRole].help);
    // a role picked from the menu also sets that role's starting dials (one undo step with the role itself)
    roleMenu.onPick = [this] (int r) { proc.trackPickRole (r); };
    startTimerHz (10);

    undoButton.onClick = [this] { undo.step (true); }; redoButton.onClick = [this] { undo.step (false); };
    undo.ignore (&undoButton); undo.ignore (&redoButton);
    addAndMakeVisible (undoButton); addAndMakeVisible (redoButton);
    helpButton.accent = [] { return fab::blue; }; helpButton.ink = [] { return fab::text; }; helpButton.edge = [] { return fab::border; }; helpButton.fill = [] { return fab::bar; };
    addAndMakeVisible (helpButton);
    modeButton.setLookAndFeel (&fab::lnf());
    licenseButton.setLookAndFeel (&fab::lnf());
    modeButton.onClick = [onMode] { if (onMode) onMode(); };
    modeButton.setTooltip ("Back to the choice between Bus and Track. Nothing is lost: every dial keeps its value.");
    addAndMakeVisible (modeButton);
    licenseButton.onClick = [this]
    {
        sk::lic::showDialog (*this, "Apothecary", [this] (const juce::String& k) { return proc.gate.activateKey (k); }, [this] { licenseButton.setVisible (false); });
    };
    licenseButton.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
    proc.gate.recheck(); licenseButton.setVisible (! proc.gate.isOk()); addChildComponent (licenseButton);

    buttonAtts.push_back (std::make_unique<ButtonAtt> (proc.apvts, kTrackParams[tBypass].id, sBypass));
    buttonAtts.push_back (std::make_unique<ButtonAtt> (proc.apvts, kTrackParams[tTargetOn].id, sHold));
    sBypass.setTooltip (kTrackParams[tBypass].help); sHold.setTooltip (kTrackParams[tTargetOn].help);
    addAndMakeVisible (sBypass); addAndMakeVisible (sHold);

    setButton.colour = [] { return fab::teal; };
    setButton.onClick = [this] { proc.trackSet(); repaint(); };
    setButton.setTooltip ("The Doctor sets the rumble filter, the five tone dials, the de-esser, the leveler, Punch and the loudness target from what it has heard of this track and the Role. It is one undo step, and every dial stays yours to move.");
    forgetButton.onClick = [this] { proc.trackListenAgain(); repaint(); };
    forgetButton.setTooltip ("Clears what the Doctor has heard, so the next SET comes from the next stretch you play.");
    addAndMakeVisible (setButton); addAndMakeVisible (forgetButton);

    // (ApMini keeps a pointer to its accent colour, so these must be the fab:: globals, not local copies)
    mini (tHp, "RUMBLE FILTER", fab::teal); mini (tDeEss, "DE-ESS", fab::teal); mini (tDeEssHz, "ESS FREQUENCY", fab::teal);
    mini (tWeight, "WEIGHT  100 Hz", fab::amber); mini (tWarmth, "WARMTH  250 Hz", fab::amber); mini (tBody, "BODY  500 Hz", fab::amber); mini (tPresence, "PRESENCE  3.5 kHz", fab::amber); mini (tAir, "AIR  9 kHz", fab::amber);
    mini (tLevel, "LEVEL", fab::violet); mini (tLevelThresh, "LEVEL THRESHOLD", fab::violet); mini (tPunch, "PUNCH", fab::violet);
    mini (tWidth, "WIDTH", fab::blue); mini (tTarget, "TARGET", fab::blue); mini (tCeiling, "CEILING", fab::blue); mini (tOutput, "OUTPUT", fab::blue);
    m[tHp]->offAt = 0.0f; m[tDeEss]->offAt = 0.0f;
    addAndMakeVisible (tipBalance);
    tipBalance.setTooltip ("What the Doctor has heard (the bright bars) against a typical balance for this Role (the outline), one bar per band. It judges the shape, not the loudness.");
    undo.ignore (&roleMenu);
}

ApTrackEditor::~ApTrackEditor() { stopTimer(); }

ApMini& ApTrackEditor::mini (int p, const juce::String& label, const juce::Colour& acc)
{
    auto s = std::make_unique<ApMini> (label, kTrackParams[p], acc);
    sliderAtts.push_back (std::make_unique<SliderAtt> (proc.apvts, kTrackParams[p].id, *s));
    s->setDoubleClickReturnValue (true, kTrackParams[p].def);
    s->setTooltip (kTrackParams[p].help);
    addAndMakeVisible (*s);
    m[(size_t) p] = s.get();
    minis.push_back (std::move (s));
    return *minis.back();
}

void ApTrackEditor::timerCallback()
{
    heard = proc.trackHeard();
    proc.trackView (live);
    repaint();
}

void ApTrackEditor::resized()
{
    roleMenu.setBounds (200, 7, 200, 26);
    helpButton.setBounds (408, 8, 24, 24);
    undoButton.setBounds (440, 7, 28, 26); redoButton.setBounds (472, 7, 28, 26);
    licenseButton.setBounds (508, 8, 100, 24);
    modeButton.setBounds (designW - 14 - 56 - 14 - 150, 8, 56, 24);
    sBypass.setBounds (designW - 14 - 150, 8, 150, 24);

    doctorR = { 14.0f, 52.0f, 450.0f, 262.0f };
    balanceR = { 14.0f, 322.0f, 450.0f, 182.0f };
    liveR = { 14.0f, 512.0f, 912.0f, 76.0f };
    cleanR = { 476.0f, 52.0f, 450.0f, 124.0f };
    toneR = { 476.0f, 184.0f, 450.0f, 188.0f };
    dynR = { 476.0f, 380.0f, 450.0f, 124.0f };
    outR = {};
    setButton.setBounds ((int) doctorR.getX() + 12, (int) doctorR.getY() + 30, 170, 28);
    forgetButton.setBounds ((int) doctorR.getX() + 190, (int) doctorR.getY() + 30, 84, 28);
    tipBalance.setBounds (balanceR.toNearestInt());

    auto place = [this] (juce::Rectangle<float> r, std::initializer_list<int> ps)
    {
        float y = r.getY() + 28.0f; const float h = 28.0f;
        for (int p : ps) { m[(size_t) p]->setBounds ((int) r.getX() + 14, (int) y, (int) r.getWidth() - 28, (int) h - 2); y += h; }
    };
    place (cleanR, { tHp, tDeEss, tDeEssHz });
    place (toneR, { tWeight, tWarmth, tBody, tPresence, tAir });
    place (dynR, { tLevel, tLevelThresh, tPunch });
    // the output row: width, target, ceiling, output sit in the live strip's right part
    const float w = 100.0f; const float lx = liveR.getRight() - 16.0f - (4.0f * w + 18.0f); float x = lx;   // 1.3.3: ends 16 px inside the strip (the last value touched its border)
    for (int p : { (int) tWidth, (int) tTarget, (int) tCeiling, (int) tOutput }) { m[(size_t) p]->setBounds ((int) x, (int) liveR.getY() + 30, (int) w, 34); x += w + 6.0f; }
    sHold.setBounds ((int) liveR.getX() + 316, (int) liveR.getY() + 36, 146, 24);
}

void ApTrackEditor::paint (juce::Graphics& g)
{
    g.fillAll (fab::bg);
    grimoire::backdropWash (g, getLocalBounds().toFloat());   // (Slate: the accent deepens toward the foot)
    g.setColour (fab::bar); g.fillRect (0, 0, designW, 40);
    g.setColour (fab::border); g.fillRect (0, 40, designW, 1);
    juce::AttributedString title; title.setJustification (juce::Justification::centredLeft);
    title.append ("APOTHE", fab::sans (15.0f, true), fab::text); title.append ("CARY", fab::sans (15.0f, true), fab::teal);
    title.append ("  TRACK", fab::sans (10.0f, true), fab::dim);
    title.draw (g, juce::Rectangle<float> (20.0f, 0.0f, 176.0f, 40.0f));
    apui::panel (g, doctorR, "DOCTOR"); apui::panel (g, balanceR, "BALANCE"); apui::panel (g, cleanR, "CLEAN");
    apui::panel (g, toneR, "TONE"); apui::panel (g, dynR, "DYNAMICS"); apui::panel (g, liveR, "NOW");
    paintDoctor (g, doctorR); paintBalance (g, balanceR); paintLive (g, liveR);
}

void ApTrackEditor::paintDoctor (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int role = std::clamp ((int) std::lround (proc.trackValue (tRole)), 0, (int) kNumRoles - 1);
    g.setFont (fab::sans (10.0f, true)); g.setColour (heard.valid ? fab::teal : fab::dim);
    juce::String st = heard.seconds < 0.05 ? juce::String ("Nothing heard yet. Play the track for a few seconds.")
                    : (heard.valid ? "Heard " + juce::String (heard.seconds, 1) + " s of " + kRoleNames[role] + ". Press LISTEN AND SET."
                                   : "Heard " + juce::String (heard.seconds, 1) + " s: keep playing, it needs about 5 s.");
    g.drawFittedText (st, juce::Rectangle<float> (r.getX() + 286.0f, r.getY() + 26.0f, r.getWidth() - 296.0f, 36.0f).toNearestInt(), juce::Justification::centredLeft, 2, 1.0f);
    // the reasons behind the last SET
    float y = r.getY() + 70.0f;
    g.setFont (fab::sans (9.5f, false));
    if (proc.trackNotes.empty())
    {
        g.setColour (fab::dim);
        g.drawFittedText ("The Doctor writes its reasons here: which dial it moved, and what it heard to do it. Nothing changes until you press LISTEN AND SET, and the dials stay yours.\n\nSteps: pick the Role, play a stretch of the track, press LISTEN AND SET.", juce::Rectangle<int> ((int) r.getX() + 14, (int) y, (int) r.getWidth() - 28, 120), juce::Justification::topLeft, 7);
    }
    else
    {
        g.setColour (fab::text);
        for (const auto& s : proc.trackNotes)
        {
            if (y > r.getBottom() - 20.0f) break;
            g.drawFittedText (juce::String (s), juce::Rectangle<int> ((int) r.getX() + 14, (int) y, (int) r.getWidth() - 28, 26), juce::Justification::topLeft, 2);
            y += 24.0f;
        }
    }
}

void ApTrackEditor::paintBalance (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int role = std::clamp ((int) std::lround (proc.trackValue (tRole)), 0, (int) kNumRoles - 1);
    const auto area = r.reduced (16.0f, 0.0f).withTrimmedTop (30.0f).withTrimmedBottom (22.0f);
    double M[kBands] = {}, T[kBands];
    auto mean = [] (const double* v) { double s = 0; for (int k = 3; k <= 6; ++k) s += v[k]; return s / 4.0; };
    for (int k = 0; k < kBands; ++k) T[k] = kRoles[role].curve[k];
    const double tm = mean (T); for (int k = 0; k < kBands; ++k) T[k] -= tm;
    if (heard.valid) { const double hm = mean (heard.bandDb); for (int k = 0; k < kBands; ++k) M[k] = heard.bandDb[k] - hm; }
    const float db0 = 6.0f, db1 = -30.0f;   // the chart spans +6 .. -30 dB
    auto yOf = [&] (double db) { return area.getY() + (float) ((db0 - juce::jlimit ((double) db1, (double) db0, db)) / (db0 - db1)) * area.getHeight(); };
    const float bw = area.getWidth() / (float) kBands;
    g.setColour (fab::border); g.drawHorizontalLine ((int) yOf (0.0), area.getX(), area.getRight());
    for (int k = 0; k < kBands; ++k)
    {
        const juce::Rectangle<float> col (area.getX() + bw * (float) k + 6.0f, area.getY(), bw - 12.0f, area.getHeight());
        if (heard.valid)
        {
            const float y = yOf (M[k]);
            g.setColour (fab::teal.withAlpha (0.55f)); g.fillRoundedRectangle (col.getX(), y, col.getWidth(), area.getBottom() - y, 2.0f);
        }
        g.setColour (fab::amber); g.drawLine (col.getX() - 2.0f, yOf (T[k]), col.getRight() + 2.0f, yOf (T[k]), 2.0f);
        g.setColour (fab::dim); g.setFont (fab::caps (8.0f));
        g.drawText (kTrackBandLabels[k], juce::Rectangle<float> (col.getX() - 4.0f, area.getBottom() + 2.0f, col.getWidth() + 8.0f, 14.0f), juce::Justification::centred, false);
    }
    g.setColour (fab::dim); g.setFont (fab::caps (8.0f));
    g.drawText ("HEARD (BARS)   TYPICAL FOR THE ROLE (LINES)   Hz", juce::Rectangle<float> (r.getX() + 12.0f, r.getY() + 8.0f, r.getWidth() - 24.0f, 14.0f), juce::Justification::centredRight, false);
}

void ApTrackEditor::paintLive (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setFont (fab::sans (10.0f, true)); g.setColour (fab::text);
    auto line = [&] (float x, const juce::String& cap, const juce::String& val)
    {
        g.setColour (fab::dim); g.setFont (fab::caps (8.0f)); g.drawText (cap, juce::Rectangle<float> (r.getX() + x, r.getY() + 26.0f, 100.0f, 12.0f), juce::Justification::centredLeft, false);
        g.setColour (fab::text); g.setFont (fab::sans (11.0f, true)); g.drawText (val, juce::Rectangle<float> (r.getX() + x, r.getY() + 40.0f, 100.0f, 18.0f), juce::Justification::centredLeft, false);
    };
    auto f1 = [] (float v) { return v < -100.0f ? juce::String ("-") : juce::String (v, 1); };
    line (14.0f, "LOUDNESS IN", f1 (live.inLufs) + " LUFS");
    line (116.0f, "LOUDNESS OUT", f1 (live.outLufs) + " LUFS");
    line (218.0f, "DE-ESS / LEVEL", juce::String (live.deEssDb, 1) + " / " + juce::String (live.levelDb, 1) + " dB");
    // (the hold-loudness switch sits at 316, the four output dials from 470)
}

//==============================================================================
ApothecaryWindow::ApothecaryWindow (ApothecaryAudioProcessor& p) : juce::AudioProcessorEditor (&p), proc (p)
{
    setResizable (true, true);
    build();
}

void ApothecaryWindow::goToPicker()
{
    proc.setMode (ApothecaryAudioProcessor::modeUnset);
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ApothecaryWindow> (this)] { if (safe != nullptr) safe->build(); });
}

void ApothecaryWindow::build()
{
    ready = false;
    content.reset();
    const int mode = proc.mode();
    juce::Component::SafePointer<ApothecaryWindow> safeSelf (this);
    auto choose = [this, safeSelf] (int m)
    {
        proc.setMode (m);
        juce::MessageManager::callAsync ([safeSelf] { if (safeSelf != nullptr) safeSelf->build(); });
    };
    if (mode == ApothecaryAudioProcessor::modeTrack)
    {
        content = std::make_unique<ApTrackEditor> (proc, [this] { goToPicker(); });
        dw = ApTrackEditor::designW; dh = ApTrackEditor::designH;
    }
    else if (mode == ApothecaryAudioProcessor::modeBus)
    {
        auto bus = std::make_unique<ApothecaryAudioProcessorEditor> (proc);
        bus->onMode = [this] { goToPicker(); };
        content = std::move (bus);
        dw = ApothecaryAudioProcessorEditor::designW; dh = ApothecaryAudioProcessorEditor::designH;
    }
    else
    {
        content = std::make_unique<apui::ModePicker> (mode, choose);
        dw = apui::ModePicker::designW; dh = apui::ModePicker::designH;
    }
    const float sc = juce::jlimit (0.7f, 2.5f, proc.editorState.uiScale);
    content->setBounds (0, 0, dw, dh);
    addAndMakeVisible (*content);
    setResizeLimits ((int) (dw * 0.7f), (int) (dh * 0.7f), (int) (dw * 2.5f), (int) (dh * 2.5f));
    if (auto* cons = getConstrainer()) cons->setFixedAspectRatio ((double) dw / (double) dh);
    setSize (juce::roundToInt (dw * sc), juce::roundToInt (dh * sc));
    ready = true;
    resized();
}

void ApothecaryWindow::resized()
{
    if (content == nullptr) return;
    const float sc = (float) getWidth() / (float) dw;
    content->setTransform (juce::AffineTransform::scale (sc));
    if (ready) proc.editorState.uiScale = sc;
}
