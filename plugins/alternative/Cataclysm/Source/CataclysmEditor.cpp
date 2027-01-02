#include "CataclysmEditor.h"
#include "SkPresetMenu.h"
#include <cmath>

using cat::Heavy;
namespace gm = sk::gm;

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;
    const juce::Point<float> kDial { 190.0f, 174.0f };   // the dial's middle, in the window

    void cataclysmPalette() { sk::rite::grimoirePalette (juce::Colour (0xffe8742a), juce::Colour (0xffff9a50)); }

    const char* const kAbout =
        "Cataclysm listens to the sound and adds what it lacks:\n"
        "- a low thump from its own hits\n"
        "- an octave below its note, when it holds one\n"
        "- more of its own lows and tail, when it is deep\n\n"
        "The loudness is held close and the top eases down a little, so you hear weight and not volume. "
        "The bar shows where your sound stood and where it stands now.\n\n"
        "Too much sub? Turn it down. A pure sub tone has nothing left to gain.\n\n"
        "Sessions made with 2.x keep their old sound until you choose the new one.";

    void mark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)   // a bolt
    {
        auto at = [&] (float x, float y) { return juce::Point<float> (r.getX() + r.getWidth() * x, r.getY() + r.getHeight() * y); };
        juce::Path p;
        p.startNewSubPath (at (0.62f, 0.0f)); p.lineTo (at (0.18f, 0.56f)); p.lineTo (at (0.46f, 0.56f)); p.lineTo (at (0.32f, 1.0f)); p.lineTo (at (0.82f, 0.40f)); p.lineTo (at (0.54f, 0.40f)); p.closeSubPath();
        g.setColour (c); g.fillPath (p);
    }
}

juce::AudioProcessorEditor* CataclysmTraits::createEditor (sk::SkProcessorBase& p)
{
    cataclysmPalette();
    // the editor is drawn at 380 wide and shown 560 wide, the suite's tall window (vectors: it stays sharp)
    struct Sized : juce::Component
    {
        explicit Sized (CataclysmProcessor& proc) : editor (proc)
        {
            setSize (560, 660);
            addAndMakeVisible (editor);
            editor.setTransform (juce::AffineTransform::scale (560.0f / (float) CataclysmEditor::kW));
        }
        CataclysmEditor editor;
    };
    return sk::rite::makeEditor<Sized> (static_cast<CataclysmProcessor&> (p));
}

//==============================================================================
HeavierDial::HeavierDial (CataclysmProcessor& p) : proc (p)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setMouseDragSensitivity (220);
    attachment = std::make_unique<juce::SliderParameterAttachment> (*p.state->getParameter (p.info (cat::pHeavier).id), *this, nullptr);
    setClassic (p.getParam (cat::pClassic) > 0.5f);
}

void HeavierDial::setClassic (bool on)
{
    classic = on;
    setDoubleClickReturnValue (true, on ? (double) cat::heavierFor (cat2::kParams[cat2::pAmount].def) : (double) cat::kParams[cat::pHeavier].def);
    setTooltip (on ? juce::String (cat2::help (cat2::pAmount)) : proc.paramHelp (cat::pHeavier));
    sk::help::setTipTitle (*this, on ? "Amount (2.x)" : "Heavier");
    repaint();
}

bool HeavierDial::hitTest (int x, int y) { return juce::Point<float> ((float) x, (float) y).getDistanceFrom (getLocalBounds().toFloat().getCentre()) <= kR + 12.0f; }

double HeavierDial::snapValue (double v, DragMode)   // whole percents, of the dial or of the old Amount
{
    return classic ? (double) cat::heavierFor (cat::classicAmount ((float) v)) : std::round (v);
}

void HeavierDial::poll()
{
    const float o = proc.linkOn() ? proc.linkOffset (cat::pHeavier) : 0.0f;
    if (std::abs (o - ringOff) > 0.002f || (o == 0.0f) != (ringOff == 0.0f)) { ringOff = o; repaint(); }
}

void HeavierDial::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    const auto& S = sk::rite::screenPal();           // the arc lies on the ink: the dark look's colours in both looks
    const auto c = getLocalBounds().toFloat().getCentre();
    const float from = -kPi * 0.75f, to = kPi * 0.75f;
    const float norm = juce::jlimit (0.0f, 1.0f, sk::motion::animate (*this, (float) valueToProportionOfLength (getValue()), 0.002f).v), at = from + (to - from) * norm;
    const bool hot = isMouseOverOrDragging();

    sk::rite::arc (g, c, kR, from, to, juce::Colour (0xff4a4436), 5.0f);
    if (norm > 0.001f)
    {
        for (float w : { 17.0f, 12.0f, 8.0f }) sk::rite::arc (g, c, kR, from, at, S.accent.withAlpha (hot ? 0.16f : 0.11f), w);
        sk::rite::arc (g, c, kR, from, at, S.accent, 5.0f);
    }
    for (int i = 0; i <= 4; ++i) gm::diamond (g, sk::rite::onCircle (c, kR + 8.5f, from + (to - from) * (float) i / 4.0f), 2.3f, juce::Colour (gm::kDark.gold));
    if (ringOff != 0.0f)                             // where Puppeteer has it now
    {
        const float a1 = from + (to - from) * juce::jlimit (0.0f, 1.0f, norm + ringOff);
        sk::rite::arc (g, c, kR + 5.0f, juce::jmin (at, a1), juce::jmax (at, a1), S.ink.withAlpha (0.85f), 1.8f);
    }

    const float r = 56.0f;
    const auto face = juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c);
    g.setColour (juce::Colour (gm::theme().panel)); g.fillEllipse (face);
    g.setColour (gm::gold (hot ? 1.0f : 0.8f)); g.drawEllipse (face, 1.1f);
    g.setColour (gm::gold (0.25f)); g.drawEllipse (face.reduced (4.0f), 0.8f);
    gm::diamond (g, sk::rite::onCircle (c, kR, at), 7.0f, S.ink);

    const double v = getValue();
    g.setColour (P.ink); g.setFont (gm::book (31.0f));
    g.drawText (juce::String (classic ? juce::roundToInt (cat::classicAmount ((float) v)) : juce::roundToInt (v)) + " %", juce::Rectangle<float> (104.0f, 40.0f).withCentre (c.translated (0.0f, -7.0f)), juce::Justification::centred, false);
    g.setColour (P.accent); g.setFont (gm::italic (15.5f));
    g.drawText (classic ? "2.x sound" : cat::wordFor (v), juce::Rectangle<float> (100.0f, 20.0f).withCentre (c.translated (0.0f, 21.0f)), juce::Justification::centred, false);
}

//==============================================================================
void WeightBar::show (const cat::Dsp::View& v, bool haveView, float dt)
{
    now = v.now; classic = v.classic; alive = haveView && now.doing != Heavy::silent && ! classic;
    const float a = 1.0f - std::exp (-dt / 0.12f);
    if (alive) { in += (now.in - in) * a; out += (now.out - out) * a; }
    lit += ((alive ? 1.0f : 0.0f) - lit) * a;
    // the sentence changes only when the sound has changed for a while (at once when it starts)
    if (now.doing != next) { next = now.doing; waited = 0.0f; }
    waited += dt;
    const float need = said == Heavy::silent || next == Heavy::untouched ? 0.12f : (next == Heavy::silent ? 1.5f : 0.7f);
    if (next != said && waited >= need) said = next;
    repaint();
}

juce::String WeightBar::sentence() const
{
    if (classic) return "Made in 2.x: playing its old sound";
    switch (said)
    {
        case Heavy::untouched:   return "Turn it up to add weight";
        case Heavy::fromHits:    return "Little low end here: building it from the sound's own body";
        case Heavy::octave:      return "Little low end here: adding an octave below its note";
        case Heavy::liftingLows: return "Lifting the low end it already has";
        case Heavy::deepSound:   return "Already deep: lifting the lows, holding the tail";
        case Heavy::pureLow:     return "A pure low tone: nothing left to add";
        default:                 return "Play a sound";
    }
}

void WeightBar::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    const auto b = getLocalBounds().toFloat();
    gm::panel (g, b.reduced (0.5f), 8.0f, juce::Colour (gm::theme().panel), 0.62f, 0.2f, {}, false);
    if (! classic)
    {
        const float x0 = 20.0f, x1 = b.getWidth() - 20.0f, y = 29.0f;
        g.setColour (P.dim); g.setFont (gm::italic (12.0f));
        g.drawText ("light", juce::Rectangle<float> (x0, 6.0f, 80.0f, 16.0f), juce::Justification::centredLeft, false);
        g.drawText ("heavy", juce::Rectangle<float> (x1 - 80.0f, 6.0f, 80.0f, 16.0f), juce::Justification::centredRight, false);
        g.setColour (P.line.withAlpha (0.6f)); g.fillRoundedRectangle (x0, y - 2.0f, x1 - x0, 4.0f, 2.0f);
        if (lit > 0.02f)
        {
            const float a = x0 + (x1 - x0) * in, z = x0 + (x1 - x0) * juce::jmax (in, out);
            const bool moved = z - a > 3.0f;
            if (moved) { g.setColour (P.accent.withAlpha (lit)); g.fillRoundedRectangle (a, y - 2.0f, z - a, 4.0f, 2.0f); }
            g.setColour (juce::Colour (gm::theme().panel)); g.fillEllipse (a - 5.5f, y - 5.5f, 11.0f, 11.0f);
            g.setColour (P.ink.withAlpha (lit)); g.drawEllipse (a - 5.0f, y - 5.0f, 10.0f, 10.0f, 1.6f);
            if (moved) gm::diamond (g, { z, y }, 6.5f, P.accent.withAlpha (lit));
            // the two names keep clear of each other and of the ends
            g.setFont (gm::book (11.0f));
            const float wa = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), "your sound") + 4.0f, wz = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), "now") + 4.0f;
            float xa = juce::jlimit (x0, x1 - wa, a - wa * 0.5f), xz = juce::jlimit (x0, x1 - wz, z - wz * 0.5f);
            if (moved && xz < xa + wa + 6.0f) { const float push = xa + wa + 6.0f - xz; const float right = juce::jmin (push, x1 - wz - xz); xz += right; xa = juce::jmax (x0, xa - (push - right)); }
            g.setColour (P.dim.withAlpha (lit)); g.drawText ("your sound", juce::Rectangle<float> (xa, y + 8.0f, wa, 14.0f), juce::Justification::centred, false);
            if (moved) { g.setColour (P.accent.withAlpha (lit)); g.drawText ("now", juce::Rectangle<float> (xz, y + 8.0f, wz, 14.0f), juce::Justification::centred, false); }
        }
    }
    g.setColour (P.ink); g.setFont (gm::italic (13.0f));
    const auto line = classic ? juce::Rectangle<float> (12.0f, 10.0f, b.getWidth() - 24.0f, 20.0f) : juce::Rectangle<float> (12.0f, 55.0f, b.getWidth() - 24.0f, 20.0f);
    g.drawFittedText (sentence(), line.toNearestInt(), juce::Justification::centred, 1, 0.8f);
}

//==============================================================================
void CataclysmEditor::Sheet::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    g.fillAll (P.bg);
    gm::panel (g, getLocalBounds().toFloat().reduced (0.5f), 12.0f, juce::Colour (gm::theme().panel), 0.75f, 0.25f, {}, false);
    g.setColour (P.accent); g.setFont (gm::book (17.0f));
    g.drawText (title, 20, 12, 220, 22, juce::Justification::centredLeft, false);
    if (text.isNotEmpty())
    {
        g.setColour (P.ink); g.setFont (gm::book (12.6f));
        g.drawFittedText (text, getLocalBounds().reduced (20, 12).withTrimmedTop (30), juce::Justification::topLeft, 40, 1.0f);
    }
}

CataclysmEditor::CataclysmEditor (CataclysmProcessor& p)
    : proc (p), dial (p), output (p, cat::pOutput, "Output"), ceiling (p, cat::pCeiling, "Ceiling"), listen (p, cat::pListen, "Hear added only"), sound2x (p, cat::pClassic, "2.x sound"), tips (this, 600)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (dial); addAndMakeVisible (bar);
    addAndMakeVisible (bypass); addAndMakeVisible (help); addAndMakeVisible (gear);
    addChildComponent (useNew); addChildComponent (key);
    addChildComponent (settings); addChildComponent (about);
    about.text = kAbout;

    bypass.setClickingTogglesState (true);
    bypass.setTooltip ("Hear the sound as it came in, at the same moment in time.");
    bypassOn = std::make_unique<juce::ButtonParameterAttachment> (*p.state->getParameter ("bypass"), bypass, nullptr);
    help.setTooltip ("What Cataclysm does");
    gear.setTooltip ("Output, ceiling and listening settings");
    gear.onClick = [this] { proc.refreshUserPresets(); about.setVisible (false); settings.setVisible (! settings.isVisible()); resized(); };
    help.onClick = [this] { settings.setVisible (false); about.setVisible (! about.isVisible()); };
    settings.close.onClick = [this] { settings.setVisible (false); };
    about.close.onClick = [this] { about.setVisible (false); };

    useNew.setTooltip ("Play this session with the new Cataclysm: one dial that listens to the sound. The settings of 2.x are kept, and the gear has the way back.");
    useNew.onClick = [this] { setClassic (false); };

    for (auto* r : { &output, &ceiling, &listen, &sound2x }) { r->gmX0 = 118.0f; settings.addChildComponent (*r); }
    settings.addChildComponent (presets2x); settings.addAndMakeVisible (light);
    presets2x.setTooltip ("Your presets: save these settings, or load one you saved. Presets from Cataclysm 2.x play with their old sound.");
    presets2x.onClick = [this] { openPresets(); };
    light.setTooltip ("The same window on parchment (kept for every Audio Summoner plugin that has it).");
    light.onClick = [this] { sk::lightmode::set (! sk::lightmode::on()); cataclysmPalette(); refreshLook(); };

    key.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
    key.onClick = [this]
    {
        sk::lic::showDialog (*this, juce::String (proc.getName()), [this] (const juce::String& k) { return proc.activateLicense (k); }, [this] { key.setVisible (false); repaint(); });
    };
    proc.recheckLicense();
    key.setVisible (! proc.licensed.load());

    classicShown = isClassic();
    refreshLook();
    setSize (kW, kH);
    startTimerHz (30);
}

CataclysmEditor::~CataclysmEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

bool CataclysmEditor::isClassic() const { return proc.getParam (cat::pClassic) > 0.5f; }
void CataclysmEditor::setClassic (bool on) { proc.setParamFromUi (cat::pClassic, on ? 1.0f : 0.0f); }

void CataclysmEditor::refreshLook()
{
    lnf.refresh();
    light.setToggleState (sk::lightmode::on(), juce::dontSendNotification);
    std::function<void (juce::Component&)> all = [&] (juce::Component& c) { c.repaint(); for (auto* k : c.getChildren()) all (*k); };
    all (*this);
}

void CataclysmEditor::openPresets()
{
    juce::PopupMenu m;
    m.setLookAndFeel (&lnf);
    for (int i = proc.numFactoryPresets(); i < proc.numPresets(); ++i) m.addItem (i + 1, proc.presetName (i), true, i == proc.getPresetIndex());
    sk::addPresetSaveItems (m, proc, proc.getPresetIndex());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presets2x), [safe = juce::Component::SafePointer<CataclysmEditor> (this)] (int r)
    {
        if (safe == nullptr || r <= 0 || sk::handlePresetSave (r, safe->proc, *safe)) return;
        safe->proc.applyPreset (r - 1);
        if (safe->isClassic()) safe->proc.state->state.setProperty (CataclysmTraits::from2x(), true, nullptr);   // (a 2.x preset: the gear offers the way back)
        safe->settings.setVisible (false);
    });
}

void CataclysmEditor::resized()
{
    const int d = juce::roundToInt ((HeavierDial::kR + 14.0f) * 2.0f);
    dial.setBounds (juce::Rectangle<int> (d, d).withCentre (kDial.roundToInt()));
    bypass.setBounds (kW - 18 - 28 - 6 - 28 - 6 - 66, 16, 66, 28);
    help.setBounds (kW - 18 - 28 - 6 - 28, 16, 28, 28);
    gear.setBounds (kW - 18 - 28, 16, 28, 28);
    bar.setBounds (20, 316, kW - 40, 82);
    useNew.setBounds (kW / 2 - 85, 352, 170, 32);
    key.setBounds (kW - 18 - 78, 419, 78, 24);

    const auto sheet = juce::Rectangle<int> (14, 62, kW - 28, 354);
    settings.setBounds (sheet); about.setBounds (sheet);
    int y = 48;
    const bool was2x = isClassic() || (bool) proc.state->state.getProperty (CataclysmTraits::from2x(), false);
    for (auto* r : { &output, &ceiling, &listen, &sound2x })
    {
        r->setVisible (r != &sound2x || was2x);
        if (r->isVisible()) { r->setBounds (22, y, sheet.getWidth() - 44, 26); y += 34; }
    }
    y += 8;
    presets2x.setVisible (true);
    const int bw = (sheet.getWidth() - 44 - 10) / 2;
    light.setBounds (22, y, bw, 32); presets2x.setBounds (22 + bw + 10, y, bw, 32);
}

void CataclysmEditor::timerCallback()
{
    cat::Dsp::View v; const bool have = proc.copyView (v);
    v.classic = isClassic();                         // (the parameter, so the window follows even while the host is stopped)
    bar.show (v, have, 1.0f / 30.0f);
    dial.poll();
    if (v.classic != classicShown || useNew.isVisible() != v.classic) { classicShown = v.classic; dial.setClassic (v.classic); useNew.setVisible (v.classic); resized(); repaint(); }
}

void CataclysmEditor::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    gm::ground (g, kW, kH, 1, [] (juce::Graphics& q)
    {
        // the blot is drawn upside down: its short points are the ones over the dial's name
        juce::Graphics::ScopedSaveState s (q);
        q.addTransform (juce::AffineTransform::rotation (kPi, kDial.x, kDial.y));
        gm::inkBlot (q, kDial, 88.0f, gm::blotColour(), 46, 0.05f);
    });
    gm::header (g, "Cataclysm", "makes any sound heavier", mark, P.accent, (float) (bypass.getX() - 65 - 6));
    brand::mark (brand::logo, { 16.0f, 10.0f, 42.0f, 40.0f }); brand::mark (brand::name, {}); brand::mark (brand::versionTag, {});
    gm::rule (g, 18.0f, (float) kW - 18.0f, 57.5f, 0.42f, 0.0f);
    g.setColour (P.ink); g.setFont (gm::book (20.0f));
    g.drawText (classicShown ? "Amount" : "Heavier", juce::Rectangle<float> (120.0f, 268.0f, 140.0f, 26.0f), juce::Justification::centred, false);
    static const char* modes[4] = { "Stereo", "Binaural", "5.1", "7.1" };
    gm::footer (g, (float) kW, 431.0f, key.isVisible() ? juce::String() : juce::String (modes[juce::jlimit (0, 3, proc.getOutputMode())]));
}
