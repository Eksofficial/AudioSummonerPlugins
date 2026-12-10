#include "SkPlaceClip.h"
#include "PrismEditor.h"
#include <algorithm>
#include "SkPresetMenu.h"
#include "SkSkinPref.h"
#include "SkOcclusionUI.h"
#include <cmath>

using namespace prm;

namespace pcon
{
    static void cream (juce::Graphics& g, juce::Rectangle<float> r, float rad = 10.0f)
    {
        if (darkSkin) { sk::slate::panel (g, r, rad); return; }
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (0.0f, 3.0f), rad);
        g.setGradientFill (juce::ColourGradient (kCreamHi, r.getX(), r.getY(), kCreamLo, r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        g.setColour (kCream); g.fillRoundedRectangle (r.reduced (1.5f), rad - 1.0f);
        g.setColour (kCreamHi.withAlpha (0.8f)); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        for (auto p : { juce::Point<float> (r.getX() + 8, r.getY() + 8), { r.getRight() - 8, r.getY() + 8 }, { r.getX() + 8, r.getBottom() - 8 }, { r.getRight() - 8, r.getBottom() - 8 } })
        {
            g.setColour (kCreamLo); g.fillEllipse (p.x - 2.5f, p.y - 2.5f, 5.0f, 5.0f);
            g.setColour (kInkDim); g.drawLine (p.x - 1.5f, p.y + 1.0f, p.x + 1.5f, p.y - 1.0f, 0.8f);
        }
    }
    static void well (juce::Graphics& g, juce::Rectangle<float> r)
    {
        if (darkSkin) { sk::slate::inset (g, r); return; }
        g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (r.translated (0.0f, 2.0f), 9.0f);
        g.setGradientFill (juce::ColourGradient (kWell.darker (0.25f), r.getX(), r.getY(), kWell.brighter (0.08f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (kWell.brighter (0.3f).withAlpha (0.6f)); g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.0f);
    }
    static void caption (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Colour c = kInkDim, juce::Justification j = juce::Justification::centredLeft)
    {
        g.setColour (c); g.setFont (darkSkin ? sk::slate::font (9.5f).withExtraKerningFactor (0.1f) : mono (9.5f)); g.drawText (darkSkin ? sk::slate::corrupt (t.toUpperCase(), (int) r.getX() * 31 + (int) r.getY()) : t, r, j, false);
    }

    void Key::paint (juce::Graphics& g)
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = isOn && isOn();
        if (screenStyle) { sk::slate::screenKey (g, b, text, font, on, over, down, lit, kScreen); return; }
        if (sw)
        {
            const float ph = 15.0f;
            const juce::Rectangle<float> pill (b.getX() + 1.0f, b.getBottom() - ph - 1.0f, b.getWidth() - 2.0f, ph);
            const juce::Colour onC = darkSkin ? sk::slate::emberHi : lit, offC = darkSkin ? sk::slate::line : kCreamLo.darker (0.35f);
            g.setColour (darkSkin ? (on ? sk::slate::ink : sk::slate::dim) : kInk); g.setFont (mono (9.5f));
            g.drawText (text, juce::Rectangle<float> (b.getX(), b.getY(), b.getWidth(), 10.0f), juce::Justification::centred, false);
            if (on) { sk::slate::halo (g, pill.getCentre(), 16.0f, onC, 0.35f); }
            g.setColour (on ? onC : offC); g.fillRoundedRectangle (pill, ph * 0.5f);
            g.setColour (juce::Colours::black.withAlpha (0.35f)); g.drawRoundedRectangle (pill, ph * 0.5f, 1.0f);
            const float kr = ph - 4.0f, kx = on ? pill.getRight() - kr - 2.0f : pill.getX() + 2.0f;
            g.setColour (over ? juce::Colour (0xfff4f4f0) : juce::Colour (0xffd9dad4)); g.fillEllipse (kx, pill.getY() + 2.0f, kr, kr);
            g.setFont (mono (7.5f)); g.setColour (on ? (darkSkin ? sk::slate::bg : kInk) : (darkSkin ? sk::slate::dim : kInk));
            g.drawText (on ? "ON" : "OFF", on ? pill.withTrimmedRight (kr + 2.0f) : pill.withTrimmedLeft (kr + 3.0f), juce::Justification::centred, false);
            return;
        }
        if (darkSkin) { sk::slate::key (g, b, text, font, on, over, down, lit == kLit ? sk::slate::emberHi : lit); return; }
        g.setColour (kCreamLo.darker (0.35f)); g.fillRoundedRectangle (b, 5.0f);
        const auto face = b.withTrimmedBottom (down ? 1.0f : 4.0f).withTrimmedTop (down ? 3.0f : 0.0f);
        if (on) { g.setColour (lit.withAlpha (0.28f)); g.fillRoundedRectangle (b.expanded (1.0f), 6.0f); }
        const juce::Colour top = on ? lit.brighter (0.35f) : (over ? kCreamHi.brighter (0.1f) : kCreamHi), bot = on ? lit : kCream;
        g.setGradientFill (juce::ColourGradient (top, face.getX(), face.getY(), bot, face.getX(), face.getBottom(), false));
        g.fillRoundedRectangle (face, 4.5f);
        g.setColour (juce::Colours::black.withAlpha (0.18f)); g.drawRoundedRectangle (face, 4.5f, 1.0f);
        g.setColour (on ? lit.darker (0.9f) : kInk);
        g.setFont (mono (font));
        g.drawText (text, face.reduced (2.0f, 0.0f), juce::Justification::centred, true);
    }

    Dial::Dial (sk::SkProcessorBase& p, int idx, juce::String lbl) : proc (p), index (idx), baseIndex (idx), label (lbl), baseLabel (lbl)
    {
        prm = proc.state->getParameter (proc.info (idx).id);
        setTooltip (proc.paramHelp (idx));
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }
    float Dial::norm() const { return prm != nullptr ? prm->convertTo0to1 (proc.getParam (index)) : 0.0f; }
    void Dial::setNorm (float n) { if (prm != nullptr) prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, n)); }
    void Dial::mouseDown (const juce::MouseEvent& e) { if (e.mods.isPopupMenu()) { sk::rnd::toggleLock (proc, index); repaint(); return; } follow(); if (prm == nullptr) return; dragging = true; startNorm = norm(); prm->beginChangeGesture(); }
    void Dial::mouseDrag (const juce::MouseEvent& e)
    {
        if (! dragging) return;
        setNorm (startNorm - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 700.0f : 170.0f));
    }
    void Dial::mouseUp (const juce::MouseEvent&) { if (dragging && prm != nullptr) prm->endChangeGesture(); dragging = false; }
    void Dial::mouseDoubleClick (const juce::MouseEvent&)
    {
        if (prm == nullptr) return;
        prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (proc.info (index).def)); prm->endChangeGesture();
    }
    void Dial::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
    {
        if (prm == nullptr) return;
        prm->beginChangeGesture(); setNorm (norm() + (w.deltaY > 0 ? 0.03f : -0.03f)); prm->endChangeGesture();
    }

    void Dial::timerCallback()
    {
        const float dt = 0.04f;
        for (auto& r : runes) r.t += dt;
        runes.erase (std::remove_if (runes.begin(), runes.end(), [] (const Rune& r) { return r.t >= r.life; }), runes.end());
        if (atMax && darkSkin)
        {
            spawnIn -= dt;
            if (spawnIn <= 0.0f && runes.size() < 3)
            {
                static juce::Random rnd;
                runes.push_back ({ 0.0f, 1.4f + 0.8f * rnd.nextFloat(), rnd.nextFloat() * 2.0f - 0.6f, rnd.nextInt (12) });
                spawnIn = 0.5f + 0.5f * rnd.nextFloat();
            }
        }
        if (runes.empty() && ! atMax) stopTimer();
        repaint();
    }

    void Dial::paint (juce::Graphics& g)
    {
        const auto b = getLocalBounds().toFloat();
        const float valueH = 14.0f, labelH = 11.0f;
        const float s = juce::jmin (b.getWidth(), b.getHeight() - valueH - labelH - 2.0f);
        const juce::Rectangle<float> kb = juce::Rectangle<float> (s, s).withCentre ({ b.getCentreX(), b.getY() + s * 0.5f });
        const float cx = kb.getCentreX(), cy = kb.getCentreY(), R = s * 0.5f;
        const float n = norm();
        auto dir = [] (float t) { const float a = juce::degreesToRadians (-135.0f + 270.0f * t); return juce::Point<float> (std::sin (a), -std::cos (a)); };
        const float ringR = R * 0.80f, ringW = R * 0.17f, capR = R * 0.62f;
        if (darkSkin) grimoire::sigilKnob (g, { cx, cy }, R - 9.0f, n, false, false, sk::slate::ember);          // Matterize's knob
        else
        {
        g.setColour (kTick);
        for (float t : { 0.0f, 0.5f, 1.0f })
        {
            const auto d = dir (t);
            g.drawLine (cx + d.x * R * 0.84f, cy + d.y * R * 0.84f, cx + d.x * R * 1.04f, cy + d.y * R * 1.04f, 2.2f);
        }
        g.setColour (kRing); g.drawEllipse (cx - ringR, cy - ringR, ringR * 2.0f, ringR * 2.0f, ringW);
        if (n > 0.002f)
        {
            juce::Path arc;
            arc.addCentredArc (cx, cy, ringR, ringR, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (-135.0f + 270.0f * n), true);
            g.setColour (col (0xff5aa9ee)); g.strokePath (arc, juce::PathStrokeType (ringW * 0.8f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        }
        for (int i = 4; i >= 1; --i)
        {
            const float e = (float) i * 1.6f;
            g.setColour (juce::Colours::black.withAlpha (0.06f)); g.fillEllipse (cx - capR - e, cy - capR - e + 3.0f, (capR + e) * 2.0f, (capR + e) * 2.0f);
        }
        g.setGradientFill (juce::ColourGradient (col (0xfff6f9fd), cx - capR * 0.5f, cy - capR, col (0xffc3cfdf), cx + capR * 0.5f, cy + capR, false));
        g.fillEllipse (cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.8f)); g.drawEllipse (cx - capR + 0.5f, cy - capR + 0.5f, capR * 2.0f - 1.0f, capR * 2.0f - 1.0f, 1.0f);
        const auto d = dir (n);
        g.setColour (col (0xff4a5668));
        g.drawLine (cx + d.x * capR * 0.52f, cy + d.y * capR * 0.52f, cx + d.x * capR * 0.86f, cy + d.y * capR * 0.86f, 3.0f);
        }

        if (linkOff != 0.0f) sk::ui::drawLinkArc (g, cx, cy, R + 1.0f, n, linkOff);   // Summoner Link: how far Puppeteer moves it
        caption (g, label.toUpperCase(), { 0.0f, kb.getBottom() + 1.0f, b.getWidth(), labelH }, kInk, juce::Justification::centred);
        if (darkSkin)
        {
            // a small rune before the name, and runes rising off the dial when it is at its maximum
            const float lw = sk::slate::font (9.5f).withExtraKerningFactor (0.1f).getStringWidthFloat (label.toUpperCase());
            const float rx = b.getCentreX() - lw * 0.5f - 7.0f;
            if (rx > 3.0f) sk::slate::rune (g, { rx, kb.getBottom() + 1.0f + labelH * 0.5f }, (int) label.hashCode() & 0x7fffffff, 0.45f, sk::slate::ember.withAlpha (0.6f));
            const auto tip = juce::Point<float> (cx + std::sin (juce::degreesToRadians (135.0f)) * (R - 8.0f), cy - std::cos (juce::degreesToRadians (135.0f)) * (R - 8.0f));
            for (const auto& ru : runes)
            {
                const float u = ru.t / ru.life;
                sk::slate::rune (g, { tip.x + ru.dx * u * 9.0f, tip.y - u * 20.0f }, ru.glyph, 0.55f, sk::slate::emberHi.withAlpha (0.7f * std::sin (juce::MathConstants<float>::pi * u)));
            }
        }
        const float vw = juce::jmin (b.getWidth(), 66.0f);
        const juce::Rectangle<float> vr (b.getCentreX() - vw * 0.5f, b.getBottom() - valueH, vw, valueH);
        if (! darkSkin) { g.setColour (kScreen); g.fillRoundedRectangle (vr, 3.0f); }
        g.setColour (kText); g.setFont (mono (9.5f));
        g.drawText (skc::formatValue (proc.info (index), proc.getParam (index)), vr, juce::Justification::centred, true);
    }

    void Screen::paint (juce::Graphics& g)
    {
        const auto b = getLocalBounds().toFloat();
        const float rad = juce::jmin (11.0f, b.getHeight() * 0.35f);
        g.setColour (darkSkin ? sk::slate::line : col (0xff090c10)); g.fillRoundedRectangle (b, rad);
        const auto in = b.reduced (1.5f);
        g.setColour (kScreen); g.fillRoundedRectangle (in, rad - 1.5f);
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip; clip.addRoundedRectangle (in, rad - 1.5f);
            g.reduceClipRegion (clip);
            if (darkSkin) sk::slate::crtScreen (g, in, kScreen, this, [&] (juce::Graphics& gg) { if (draw) draw (gg, in); });
            else if (draw) draw (g, in);
            if (! darkSkin)
            {
            g.setColour (juce::Colours::black.withAlpha (0.16f));
            for (float y = in.getY() + 1.0f; y < in.getBottom(); y += 3.0f) g.fillRect (in.getX(), y, in.getWidth(), 1.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, in.getCentreX(), in.getCentreY(),
                                                     juce::Colours::black.withAlpha (0.45f), in.getX(), in.getY(), true));
            g.fillRect (in);
            g.setColour (juce::Colours::white.withAlpha (0.025f));
            g.fillRoundedRectangle (in.reduced (3.0f).withHeight (in.getHeight() * 0.35f), rad * 0.6f);
            }
        }
    }
}

//==============================================================================
juce::AudioProcessorEditor* PrismTraits::createEditor (sk::SkProcessorBase& p)
{
    skc::grimoireAccent() = { juce::Colour (0xffb9d8ff), juce::Colour (0xffeef6ff), juce::Colour (0xffd8d2c4), juce::Colour (0xff8fc0ff) };
    auto content = std::make_unique<PrismConsole> (static_cast<PrismProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), PrismConsole::kW, PrismConsole::kH, 0.7f);
}

//==============================================================================
pcon::Key* PrismConsole::key (const juce::String& text, juce::Rectangle<int> b, float font, std::function<bool()> on, std::function<void()> click, const juce::String& tip)
{
    auto k = std::make_unique<pcon::Key> (text);
    k->font = font; k->isOn = std::move (on); k->onClick = std::move (click); k->setTooltip (tip); k->setBounds (b);
    addAndMakeVisible (*k); if (building) reg (*k);
    keys.push_back (std::move (k));
    return keys.back().get();
}

pcon::Dial* PrismConsole::dial (int param, const juce::String& label, juce::Rectangle<int> b)
{
    auto d = std::make_unique<pcon::Dial> (typed, param, label);
    d->setBounds (b);
    addAndMakeVisible (*d); if (building) reg (*d);
    dials.push_back (std::move (d));
    return dials.back().get();
}

// a click on a lane of the main screen, or on a row of the list of lines, chooses that line: the dials below follow it
class PrismConsole::LinePick : public juce::Component
{
public:
    LinePick (PrismConsole& o, bool lanes) : owner (o), isLanes (lanes) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int n = juce::jlimit (1, 4, juce::roundToInt (owner.typed.getParam (prm::pLines)));
        const auto r = getLocalBounds().toFloat();
        int row;
        if (isLanes) { const auto in = r.reduced (1.5f).reduced (14.0f, 8.0f).withTrimmedTop (26.0f); row = (int) ((e.position.y - in.getY()) / (in.getHeight() / (float) n)); }
        else row = (int) ((e.position.y - 1.5f - 20.0f) / 17.0f);
        if (row >= 0 && row < (isLanes ? n : 4)) owner.selectLine (row);
    }
private:
    PrismConsole& owner; bool isLanes;
};

namespace
{
    struct PStyle
    {
        static juce::Colour lit() { return pcon::darkSkin ? sk::slate::emberHi : pcon::kLit; }
        static juce::Colour text() { return pcon::kText; }
        static juce::Colour dim() { return pcon::kTextDim; }
        static juce::Font font (float s) { return pcon::mono (s); }
    };
    const juce::Colour kLineCols[4] = { juce::Colour (0xffff9bb8), juce::Colour (0xff8fd1ff), juce::Colour (0xff9be88a), juce::Colour (0xffffc46b) };
    const juce::Colour kTableB (0xffffb066);
}

PrismConsole::PrismConsole (PrismProcessor& p) : typed (p)
{
    using namespace pcon;
    applySkin (sk::skinpref::pick ((bool) typed.state->state.getProperty ("darkSkin", false) ? 1 : 0) >= 1);
    skc::applyStyle();
    lnf.refresh();
    setLookAndFeel (&lnf);
    setSize (kW, kH);
    setWantsKeyboardFocus (false);
    for (int i = 0; i < 24; ++i) pulses.reserve (24);

    // ---- header
    brand.draw = [] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (kText); g.setFont (mono (17.0f)); g.drawText ("PRISM", r.withTrimmedLeft (12.0f).withTrimmedBottom (8.0f), juce::Justification::centredLeft, false);
        g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText ("DELAY + CRYSTALLIZER", r.withTrimmedLeft (13.0f).withTrimmedTop (r.getHeight() - 11.0f), juce::Justification::centredLeft, false);
    };
    addAndMakeVisible (brand);
    presetScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const int i = typed.getPresetIndex();
        juce::String n = juce::isPositiveAndBelow (i, typed.numPresets()) ? typed.presetName (i) : juce::String ("Custom");
        if (typed.presetIsEdited()) n << " *";
        g.setColour (kTextDim); g.setFont (mono (10.0f)); g.drawText (juce::String (i + 1).paddedLeft ('0', 2), r.withTrimmedLeft (10.0f), juce::Justification::centredLeft, false);
        g.setColour (kText); g.setFont (mono (12.0f)); g.drawText (n.toUpperCase(), r.withTrimmedLeft (34.0f).withTrimmedRight (8.0f), juce::Justification::centredLeft, true);
    };
    addAndMakeVisible (presetScreen);
    presetScreen.setInterceptsMouseClicks (true, false);
    presetScreen.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    presetScreen.addMouseListener (this, false);

    prevKey.text = "<"; nextKey.text = ">";
    prevKey.font = nextKey.font = 14.0f;
    prevKey.setTooltip ("Previous preset"); nextKey.setTooltip ("Next preset");
    prevKey.onClick = [this] { const int n = typed.numPresets(); if (n > 0) typed.applyPreset ((typed.getPresetIndex() + n - 1) % n); };
    nextKey.onClick = [this] { const int n = typed.numPresets(); if (n > 0) typed.applyPreset ((typed.getPresetIndex() + 1) % n); };
    addAndMakeVisible (prevKey); addAndMakeVisible (nextKey);

    bypassKey.text = "BYPASS"; bypassKey.lit = kRed; bypassKey.font = 11.0f;
    bypassKey.isOn = [this] { auto* b = typed.state->getParameter ("bypass"); return b != nullptr && b->getValue() > 0.5f; };
    bypassKey.onClick = [this] { flip ("bypass"); };
    bypassKey.setTooltip ("Pass the sound through untouched.");
    addAndMakeVisible (bypassKey);

    typed.recheckLicense();                                                    // a paid plugin: ENTER KEY until a key is given
    licenceKey.text = "ENTER KEY"; licenceKey.font = 10.0f; licenceKey.lit = kRed;
    licenceKey.isOn = [] { return true; };
    licenceKey.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
    licenceKey.onClick = [this]
    {
        sk::lic::showDialog (*this, juce::String (typed.getName()), [this] (const juce::String& k) { return typed.activateLicense (k); },
                             [this] { licenceKey.setVisible (false); });
    };
    addChildComponent (licenceKey);
    licenceKey.setVisible (! typed.licensed.load());

    skinKey.font = 9.5f;
    skinKey.isOn = [] { return darkSkin; };
    skinKey.text = darkSkin ? "LIGHT" : "DARK";
    skinKey.setTooltip ("Switch between the cream console and the dark one. Every console window on this computer opens in it.");
    skinKey.onClick = [this]
    {
        applySkin (! darkSkin);
        sk::slate::haunt().open(); panelCache = {};
        typed.state->state.setProperty ("darkSkin", darkSkin, nullptr); sk::skinpref::save (darkSkin ? 1 : 0);
        skinKey.text = darkSkin ? "LIGHT" : "DARK";
        repaint();
    };
    addAndMakeVisible (skinKey);
    if (typed.binauralOffered())                                                // the monitor key (SkMonitor.h): Binaural, Lo/Ro, Lt/Rt, Mono; saved with the session
    {
        binKey.text = sk::mon::keyText (typed.getMonitor()); binKey.font = 9.0f; binKey.lit = kLit;
        binKey.isOn = [this] { return typed.getMonitor() != sk::mon::off; };
        binKey.onClick = [this]
        {
            juce::PopupMenu m;
            m.addSectionHeader ("MONITOR (not in the bounce: set Off before you export)");
            for (int i = 0; i < sk::mon::kModes; ++i) m.addItem (i + 1, sk::mon::name (i), true, typed.getMonitor() == i);
            m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&binKey), [this] (int r)
            {
                if (r <= 0) return;
                typed.setMonitor (r - 1); binKey.text = sk::mon::keyText (r - 1); binKey.repaint(); repaint();
            });
        };
        binKey.setTooltip ("Monitor: how you hear the output. Binaural folds the speakers to your ears (headphones); Lo/Ro and Lt/Rt are the standard stereo fold-downs; Mono is a phone or TV speaker. On a stereo track the plugin runs as virtual 7.1 for each of them, so the placement can be heard. Monitoring only: set it to Off before you bounce.");
        addAndMakeVisible (binKey);
    }

    helpButton.accent = [] { return kLit; };
    helpButton.ink = [] { return kText; };
    helpButton.edge = [] { return kInkDim; };
    helpButton.fill = [] { return kScreen; };
    addAndMakeVisible (helpButton);

    // ---- the screens
    mainScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawLanes (g, r); if (darkSkin) sk::slate::cracks (g, r); };
    statusScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawStatus (g, r); };
    hexScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawHex (g, r); };
    timesScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawLineTimes (g, r); };
    chainScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawChain (g, r); };
    for (auto* s : { &mainScreen, &statusScreen, &hexScreen, &timesScreen, &chainScreen }) addAndMakeVisible (*s);

    // ---- places (the same grid as Temper's)
    brand.setBounds (30, 19, 190, 30);
    prevKey.setBounds (234, 20, 34, 28); presetScreen.setBounds (272, 19, 164, 30); nextKey.setBounds (440, 20, 32, 28); randKey.setBounds (476, 20, 32, 28);
    randKey.text = "RND"; randKey.font = 8.5f; randKey.isOn = [] { return false; };
    randKey.onClick = [this] { randomisePage(); };
    randKey.onRightClick = [this] { randMenu(); };
    randKey.setTooltip ("Randomise this page: every dial and choice key on it moves to a random value in a safe range. Right-click a dial or a key to lock it (a padlock shows). Output, Ceiling, Solo, Mute and the like are never moved. Right-click RND to undo the last random or unlock the page.");
    addAndMakeVisible (randKey);
    pageKey1.text = "MAIN"; pageKey2.text = "EXTRAS"; pageKey1.font = pageKey2.font = 9.0f;
    pageKey1.isOn = [this] { return page == 0; }; pageKey2.isOn = [this] { return page == 1; };
    pageKey1.onClick = [this] { setPage (0); }; pageKey2.onClick = [this] { setPage (1); };
    pageKey1.setTooltip ("The main page."); pageKey2.setTooltip ("The extras page: where the echoes sit in a surround room, a line matrix, groove, ducking and what happens when the song stops. Saved with the preset.");
    pageKey1.setBounds (512, 20, 44, 28); pageKey2.setBounds (558, 20, 50, 28);
    addAndMakeVisible (pageKey1); addAndMakeVisible (pageKey2);
    thirdKey.text = "GAME"; thirdKey.font = 8.5f; thirdKey.screenStyle = true; thirdKey.isOn = [this] { return page == 2; }; thirdKey.onClick = [this] { setPage (2); };
    thirdKey.setTooltip ("The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    thirdKey.setBounds (164, 21, 52, 16); addAndMakeVisible (thirdKey);                    // in the title screen, top right
    helpButton.setBounds (612, 21, 26, 26);
    licenceKey.setBounds (648, 20, 80, 28);
    skinKey.setBounds (734, 20, 50, 28);
    bypassKey.setBounds (790, 20, 80, 28);
    if (typed.binauralOffered()) { licenceKey.setBounds (646, 20, 64, 28); binKey.setBounds (714, 20, 46, 28); skinKey.setBounds (764, 20, 46, 28); bypassKey.setBounds (814, 20, 56, 28); }

    statusScreen.setBounds (28, 72, 246, 102);

    // timing unit
    key ("TEMPO SYNC", { 28, 198, 120, 26 }, 11.0f, [this] { return typed.getParam (pSync) > 0.5f; }, [this] { flip (typed.info (pSync).id); }, typed.paramHelp (pSync));
    key ("FREEZE", { 154, 198, 94, 26 }, 11.0f, [this] { return typed.getParam (pFreeze) > 0.5f; }, [this] { flip (typed.info (pFreeze).id); }, typed.paramHelp (pFreeze));
    key ("...", { 252, 198, 22, 26 }, 11.0f, [] { return false; }, [this] { openPop (1); }, "Freeze settings: how long a Freeze lasts and what happens to the echoes when the song stops (the tail).");
    dial (pWobble, "Wobble", { 110, 238, 82, 84 }); dial (pDuck, "Duck", { 192, 238, 82, 84 });
    key ("...", { 254, 236, 22, 18 }, 10.0f, [] { return false; }, [this] { openPop (0); }, "Duck settings: what it listens to, how fast the echoes duck and how fast they come back.");

    // the main screen and the topology
    mainScreen.setBounds (298, 128, 414, 216);
    for (int i = 0; i < 4; ++i)
        key (juce::String (kTopologyNames[i]).toUpperCase(), { 298 + i * 105, 70, 98, 36 }, 11.5f,
             [this, i] { return juce::roundToInt (typed.getParam (pTopology)) == i; }, [this, i] { typed.setParamFromUi (pTopology, (float) i); }, typed.paramHelp (pTopology));

    // the delay mode: a hexagon and four keys
    hexScreen.setBounds (736, 72, 136, 74);
    for (int i = 0; i < 4; ++i)
        key (juce::String (kModeNames[i]).toUpperCase(), { 736 + (i % 2) * 70, 150 + (i / 2) * 26, 66, 24 }, i == 3 ? 8.0f : 9.5f,
             [this, i] { return juce::roundToInt (typed.getParam (pMode)) == i; }, [this, i] { typed.setParamFromUi (pMode, (float) i); }, typed.paramHelp (pMode));

    // blend and lines
    dial (pMix, "Mix", { 736, 228, 68, 70 }); dial (pOutput, "Output", { 804, 228, 68, 70 });
    for (int i = 0; i < 4; ++i)
    {
        // a switch for each line: ON means the line runs. Turning one on turns on the lines below it; turning one off turns off the ones above it. Line 1 always runs.
        auto* k = key (juce::String (i + 1), { 736 + i * 34, 318, 34, 28 }, 12.0f,
                       [this, i] { return juce::roundToInt (typed.getParam (pLines)) >= i + 1; },
                       [this, i] { const int n = juce::roundToInt (typed.getParam (pLines)); if (i == 0) return; typed.setParamFromUi (pLines, (float) (n >= i + 1 ? i : i + 1)); },
                       "Line " + juce::String (i + 1) + " on or off. Turning a line on also turns on the lines below it; turning one off turns off the lines above it. Line 1 always runs. "
                         + typed.paramHelp (pLines));
        k->sw = true;
    }

    // the delay and the echo effects: one set of dials, and it shows the line you have chosen (click a lane or a row of the list)
    for (int L = 0; L < 4; ++L)
    {
        const int cell[4][2] = { { 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 } };
        const int dl[4] = { lTime, lFeedback, lPitch, lReverse };
        const char* dn[4] = { "Time", "Feedback", "Pitch", "Reverse" };
        for (int i = 0; i < 4; ++i)
        {
            auto* d = dial (pL (L, dl[i]), dn[i], { 462 + cell[i][0] * 104, 388, 100, 94 });
            if (dl[i] == lTime) { d->altIndex = pL (L, lDiv); d->altLabel = "Note"; d->altOn = [this] { return typed.getParam (pSync) > 0.5f; }; }
            lineDials[L].push_back (d);
        }
        const int fx[6] = { lHighPass, lLowPass, lSat, lDist, lBits, lRate };
        const char* fn[6] = { "High Pass", "Low Pass", "Saturation", "Distortion", "Bit Depth", "Crush Rate" };
        for (int i = 0; i < 6; ++i) lineDials[L].push_back (dial (pL (L, fx[i]), fn[i], { 28 + (i % 4) * 102, 388 + (i / 4) * 100, 100, 94 }));
        lineDials[L].push_back (dial (pL (L, lSmear), "Smear", { 28, 238, 82, 84 }));
    }
    dial (pGrain, "Grain", { 462, 488, 100, 94 }); dial (pSpread, "Spread", { 566, 488, 100, 94 });
    timesScreen.setBounds (462 + 2 * 104 + 2, 388 + 100 + 2, 204, 88);
    chainScreen.setBounds (28 + 2 * 102, 388 + 100 + 2, 204, 88);
    pickLane = std::make_unique<LinePick> (*this, true);  pickLane->setBounds (mainScreen.getBounds());  addAndMakeVisible (*pickLane);
    pickRow = std::make_unique<LinePick> (*this, false);  pickRow->setBounds (timesScreen.getBounds());  addAndMakeVisible (*pickRow);
    selectLine (0);
    sk::slate::haunt().open();
    startTimerHz (30);

    // =========================================================================
    // PAGE 2 (EXTRAS) and PAGE 3 (GAME) are a drawer: the echo graph stays on top, the settings are below it. Drag the dots and squares in the two room graphs.
    auto sharedGraph = [this]
    {
        extraPanels.push_back ({ { 20, 64, 860, 126 }, false, building });
        extraScreen ({ 28, 72, 844, 110 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawLanes (g, r); if (darkSkin) sk::slate::cracks (g, r); });
    };
    auto dragScreen = [this] (pcon::Screen* s, bool tables)
    {
        s->setInterceptsMouseClicks (true, false); s->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        auto inner = [s] { return s->getLocalBounds().toFloat().reduced (1.5f); };
        s->onDown = [this, inner, tables] (juce::Point<float> p) { roomDown (p, inner(), tables); };
        s->onDrag = [this, inner] (juce::Point<float> p) { roomDrag (p, inner()); };
        s->onUp = [this] { dragLine = -1; };
        s->onWheel = [this, inner, tables] (juce::Point<float> p, float dy) { roomWheel (p, dy, inner(), tables); };
    };
    const auto note = [this] (juce::Rectangle<int> b, juce::String text, float font = 8.5f)
    {
        extraScreen (b, [text, font] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (font)); g.drawFittedText (text, r.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 12); });
    };

    for (auto* c : getChildren())                                         // everything made so far is page 1 (except the header)
        if (c != &brand && c != &presetScreen && c != &prevKey && c != &nextKey && c != &helpButton && c != &licenceKey && c != &skinKey && c != &binKey && c != &bypassKey && c != &pageKey1 && c != &pageKey2 && c != &thirdKey)
            pageOf.push_back ({ c, 0 });

    // ---- EXTRAS: the room, groove and wobble
    building = 1;
    sharedGraph();
    extraPanels.push_back ({ { 20, 198, 500, 420 }, false, 1 }); extraPanels.push_back ({ { 528, 198, 352, 420 }, false, 1 });
    extraCaps = { { "WHERE THE ECHOES LAND . DRAG A DOT", { 34, 203, 330, 14 } }, { "GROOVE AND WOBBLE", { 542, 203, 260, 14 } } };
    dragScreen (extraScreen ({ 28, 222, 320, 388 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawRoom (g, r); }), false);
    cycleKey (pPath, { 356, 222, 156, 26 });
    dial (pStep, "Step", { 356, 254, 78, 90 }); dial (pDistance, "Radius", { 434, 254, 78, 90 }); dial (pRearLvl, "Rear", { 356, 348, 78, 90 });
    extraScreen ({ 356, 444, 156, 166 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText (juce::String (view.slots >= 6 ? "Surround track: " : "Stereo track: ") + "drag a dot to place its line (its angle and how far out it sits): it stays where you put it while the Echo Path turns it; the ring is where it sounds now. The wheel over a dot is its level. Circle moves each repeat on by Step degrees. On a stereo track the angles set the pan.", r.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 14); });
    dial (pSwing, "Swing", { 540, 224, 108, 96 }); dial (pHumanize, "Humanize", { 649, 224, 108, 96 }); dial (pWobRate, "Wobble rate", { 758, 224, 108, 96 });
    dial (pGlide, "Glide", { 540, 324, 108, 96 });
    key ("TAP TEMPO", { 658, 330, 206, 28 }, 10.0f, [] { return false; },
         [this]
         {
             // the average of the last taps sets the Time of every line (keeping their ratios); in sync the song's tempo rules, so it does nothing
             if (typed.getParam (pSync) > 0.5f) return;
             const double now = juce::Time::getMillisecondCounterHiRes();
             if (! taps.empty() && now - taps.back() > 2200.0) taps.clear();
             taps.push_back (now); if (taps.size() > 5) taps.erase (taps.begin());
             if (taps.size() < 2) return;
             const double ms = juce::jlimit (10.0, 2000.0, (taps.back() - taps.front()) / (double) (taps.size() - 1));
             const float old0 = std::max (10.0f, typed.getParam (pL (0, lTime)));
             for (int i = 0; i < kLines; ++i) typed.setParamFromUi (pL (i, lTime), (float) juce::jlimit (10.0, 2000.0, ms * typed.getParam (pL (i, lTime)) / old0));
         }, "Tap the beat: the Time of every line follows the last few taps (their ratios stay). With Tempo Sync on, the song's tempo rules instead.");
    cycleKey (pWobShape, { 658, 364, 206, 28 });
    note ({ 540, 430, 324, 180 }, "Swing delays every other echo. Humanize loosens the timing. Wobble rate is the speed of the Wobble dial on the main page; Glide is how slowly a Time change slides.\n\nDuck and Freeze have their own settings: the ... keys beside them on the main page.", 9.0f);

    // ---- GAME: the place tables, the room size, the magic trail
    building = 2;
    gameBand (pTrail, "Trail");                                                 // the game dial, THE GAME SENDS, Distance (SkGameBand.h)
    extraPanels.push_back ({ { 20, 198, 500, 420 }, false, 2 }); extraPanels.push_back ({ { 528, 198, 352, 142 }, false, 2 }); extraPanels.push_back ({ { 528, 348, 352, 270 }, false, 2 });
    extraCaps.push_back ({ "WHERE THE ECHOES SIT . DRAG A CIRCLE OR A SQUARE", { 34, 203, 400, 14 }, 2 }); extraCaps.push_back ({ "MAGIC TRAIL", { 542, 203, 260, 14 }, 2 }); extraCaps.push_back ({ "THE WALL . THE OUTPUT", { 542, 353, 300, 14 }, 2 });
    dragScreen (extraScreen ({ 28, 222, 320, 388 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawTables (g, r); }), true);
    dial (pBetween, "Between", { 356, 222, 78, 86 }); dial (pSize, "Room size", { 434, 222, 78, 86 });
    key ("GO TO A", { 356, 312, 76, 24 }, 10.0f, [] { return false; }, [this] { typed.setParamFromUi (pBetween, 0.0f); }, "Table A: the circles.");
    key ("GO TO B", { 436, 312, 76, 24 }, 10.0f, [] { return false; }, [this] { typed.setParamFromUi (pBetween, 100.0f); }, "Table B: the squares.");
    dial (pBDistance, "B radius", { 356, 342, 78, 86 });
    key ("COPY A TO B", { 434, 356, 80, 26 }, 8.0f, [] { return false; }, [this]
    {
        for (int i = 0; i < 4; ++i) { typed.setParamFromUi (pBAngle0 + i, tableAng (false, i)); typed.setParamFromUi (pBLvl0 + i, typed.getParam (pLvl0 + i)); }
        typed.setParamFromUi (pBDistance, typed.getParam (pDistance));
    }, "Make table B the same as table A, to start from where you are.");
    extraScreen ({ 356, 436, 156, 174 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("Circles are table A, squares table B, the dots where the echoes are now. Drag a circle to place a line (its angle, and how far out it sits); it stays put whether the Echo Path moves it or not: the ring is where it sounds now. The wheel over it is its level. Between slides them along the dotted way. Room size scales every line's time (50 leaves it).", r.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 14); });
    dial (pTrail, "Trail", { 540, 222, 82, 88 }); dial (pTrailLen, "Length", { 622, 222, 82, 88 }); dial (pTrailRoot, "Pitch", { 704, 222, 82, 88 }); dial (pTrailSpin, "Spin", { 786, 222, 82, 88 });
    cycleKey (pTrailScale, { 544, 312, 150, 24 });
    key ("FIRE", { 700, 312, 168, 24 }, 11.0f, [] { return false; }, [this] { typed.sendCommand (0); }, "Ring the trail now, with nothing coming in: a short run of the notes, to hear what it does.");
    extraScreen ({ 536, 372, 166, 128 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        sk::game::titleT<PStyle> (g, r, "BEHIND THE WALL");
        sk::occ::drawRoom (g, r.withTrimmedTop (16.0f), sk::occ::slotsFor (typed.getTotalNumOutputChannels()), typed.getParam (pOcc) * 0.01f,
                           typed.getParam (pOccSide), typed.getParam (pOccWidth), juce::Colour (0xffff8a6a), pcon::kText, pcon::kTextDim);
    });
    extraScreen ({ 706, 372, 166, 128 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::titleT<PStyle> (g, r, "EVERY SPEAKER"); sk::game::drawMetersT<PStyle> (g, r.withTrimmedTop (22.0f).reduced (6.0f, 4.0f), meters); });
    dial (pOcc, "Occlusion", { 536, 506, 84, 104 }); dial (pOccSide, "Side", { 620, 506, 84, 104 }); dial (pOccWidth, "Width", { 704, 506, 84, 104 }); dial (pOccLeak, "Leak", { 788, 506, 84, 104 });
    building = 0;

    // ---- the Duck and Freeze panels (they open over the main page, beside the keys that open them)
    makePop();
}

void PrismConsole::makePop()
{
    pop.draw = [] (juce::Graphics& g, juce::Rectangle<float> b, const juce::String& title, const juce::String& note)
    {
        pcon::cream (g, b, 10.0f);
        g.setColour (pcon::kInk); g.setFont (pcon::mono (9.5f)); g.drawText (title, b.withTrimmedLeft (12.0f).withHeight (24.0f), juce::Justification::centredLeft, true);
        g.setColour (pcon::kInkDim); g.setFont (pcon::mono (7.5f, false)); g.drawFittedText (note, juce::Rectangle<int> (12, (int) b.getBottom() - 34, (int) b.getWidth() - 24, 30), juce::Justification::topLeft, 3);
    };
    addChildComponent (pop);
    const int duck = pop.add ("DUCK . WHAT IT LISTENS TO AND HOW FAST", "Duck lowers the echoes while the sound plays (the Duck dial on the main page is how much).", { 286, 196, 340, 204 });
    const int frz  = pop.add ("FREEZE AND THE TAIL", "Freeze lets go after this many bars. When the song stops: Ring Out leaves the echoes, Cut stops them, Fade turns them down over Tail fade.", { 286, 196, 340, 204 });
    auto addDial = [this] (int w, int param, const juce::String& label, juce::Rectangle<int> b)
    {
        auto d = std::make_unique<pcon::Dial> (typed, param, label); d->setBounds (b); pop.panels[(size_t) w]->addAndMakeVisible (*d);
        dials.push_back (std::move (d));
    };
    auto addCycle = [this] (int w, int param, juce::Rectangle<int> b)
    {
        auto k = std::make_unique<pcon::Key>(); auto* kp = k.get();
        k->font = 9.5f; k->isOn = [] { return false; }; k->setBounds (b);
        k->onClick = [this, param] { sk::slate::pickChoice (typed, param, cycles); };
        k->setTooltip (typed.paramHelp (param) + " Click to choose.");
        pop.panels[(size_t) w]->addAndMakeVisible (*k); cycles.push_back ({ kp, param }); keys.push_back (std::move (k));
    };
    addCycle (duck, pDuckKey, { 12, 32, 316, 24 });
    addDial (duck, pDuckAtk, "Attack", { 12, 62, 104, 100 }); addDial (duck, pDuckRel, "Release", { 118, 62, 104, 100 }); addDial (duck, pDuckSens, "Sensitivity", { 224, 62, 104, 100 });
    addCycle (frz, pTail, { 12, 32, 316, 24 });
    addDial (frz, pFade, "Tail fade", { 12, 62, 104, 100 }); addDial (frz, pFrzBars, "Freeze length", { 118, 62, 104, 100 });
}
void PrismConsole::openPop (int which) { pop.show (which, getLocalBounds()); }
void PrismConsole::closePop() { pop.setVisible (false); }

// ---- dragging the room (EXTRAS) and the place tables (GAME)
namespace
{
    struct Ring { juce::Point<float> c; float R; };
    Ring ringOf (juce::Rectangle<float> r) { return { { r.getCentreX(), r.getCentreY() + 8.0f }, std::min (r.getWidth() * 0.5f - 24.0f, r.getHeight() * 0.5f - 22.0f) }; }
    juce::Point<float> ringAt (const Ring& k, float rad, float deg) { const float a = juce::degreesToRadians (deg); return { k.c.x + std::sin (a) * rad, k.c.y - std::cos (a) * rad }; }
    float ringRad (const Ring& k, float d) { return k.R * (0.2f + 0.8f * juce::jlimit (0.0f, 1.0f, d)); }                  // 0 = near the middle (spread over every speaker), 1 = at the speakers
    float radFrac (const Ring& k, float len) { return juce::jlimit (0.0f, 1.0f, (len / k.R - 0.2f) / 0.8f); }
}

// where line i is placed (its angle before the Echo Path moves it), and how far out (a share of the Distance)
float PrismConsole::placedAng (int i) const
{
    if (haveView) return view.placedAngle[(size_t) i];
    return tableAng (false, i);
}
float PrismConsole::tableAng (bool tableB, int i) const
{
    const int base = tableB ? pBAngle0 : pAngle0;
    double a[4]; for (int q = 0; q < 4; ++q) a[q] = typed.getParam (base + q);
    if (prm::anglesAtDefault (a)) return (float) prm::autoAngle (juce::jlimit (1, 4, juce::roundToInt (typed.getParam (pLines))), i);
    return (float) a[i];
}
void PrismConsole::materialiseAngles (bool tableB)
{
    const int base = tableB ? pBAngle0 : pAngle0;
    double a[4]; for (int q = 0; q < 4; ++q) a[q] = typed.getParam (base + q);
    if (! prm::anglesAtDefault (a)) return;
    const float f[4] = { tableAng (tableB, 0), tableAng (tableB, 1), tableAng (tableB, 2), tableAng (tableB, 3) };
    for (int q = 0; q < 4; ++q) typed.setParamFromUi (base + q, f[q]);
}
float PrismConsole::placedDist (int i) const { return typed.getParam (pDistance) * 0.01f * typed.getParam (pLDist0 + i) * 0.01f; }

void PrismConsole::roomDown (juce::Point<float> p, juce::Rectangle<float> r, bool tables)
{
    const auto k = ringOf (r);
    const int n = juce::jlimit (1, 4, juce::roundToInt (typed.getParam (pLines)));
    const float dB = typed.getParam (pBDistance) * 0.01f;
    float best = 18.0f; dragLine = -1; dragB = false;
    for (int i = 0; i < n; ++i)                                                   // the dots are grabbed where they are placed, not where the Echo Path has taken them
    {
        const float aA = tables ? tableAng (false, i) : placedAng (i);
        const float dd = p.getDistanceFrom (ringAt (k, ringRad (k, placedDist (i)), aA));
        if (dd < best) { best = dd; dragLine = i; dragB = false; }
        if (tables)
        {
            const float db = p.getDistanceFrom (ringAt (k, ringRad (k, dB), tableAng (true, i)));
            if (db < best) { best = db; dragLine = i; dragB = true; }
        }
    }
    dragTables = tables;
    if (dragLine >= 0) { materialiseAngles (dragB); roomDrag (p, r); }
}

void PrismConsole::roomDrag (juce::Point<float> p, juce::Rectangle<float> r)
{
    if (dragLine < 0) return;
    const auto k = ringOf (r);
    const float dx = p.x - k.c.x, dy = p.y - k.c.y, len = std::sqrt (dx * dx + dy * dy), frac = radFrac (k, len);
    if (len > 5.0f) typed.setParamFromUi (dragB ? pBAngle0 + dragLine : pAngle0 + dragLine, (float) juce::roundToInt (juce::radiansToDegrees (std::atan2 (dx, -dy))));
    if (dragB) { typed.setParamFromUi (pBDistance, (float) juce::roundToInt (frac * 100.0f)); return; }
    float g = typed.getParam (pDistance) * 0.01f;
    if (g < 0.05f) { typed.setParamFromUi (pDistance, 100.0f); g = 1.0f; }
    typed.setParamFromUi (pLDist0 + dragLine, (float) juce::roundToInt (juce::jlimit (0.0f, 1.0f, frac / g) * 100.0f));
}

void PrismConsole::roomWheel (juce::Point<float> p, float dy, juce::Rectangle<float> r, bool tables)
{
    roomDown (p, r, tables);
    if (dragLine < 0) return;
    const int idx = (dragB ? pBLvl0 : pLvl0) + dragLine;
    typed.setParamFromUi (idx, juce::jlimit (-24.0f, 6.0f, typed.getParam (idx) + dy * 6.0f));
    dragLine = -1;
}

void PrismConsole::selectLine (int L)
{
    sel = juce::jlimit (0, 3, L);
    for (int i = 0; i < 4; ++i) for (auto* d : lineDials[i]) { d->setVisible (page == 0 && i == sel); d->setAlpha (1.0f); }
    repaint();
}

void PrismConsole::flip (const char* id)
{
    if (auto* prm = typed.state->getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->getValue() < 0.5f ? 1.0f : 0.0f);
        prm->endChangeGesture();
    }
}

void PrismConsole::presetMenu()
{
    juce::PopupMenu m;
    const int cur = typed.getPresetIndex();
    sk::fillPresetMenu (m, typed, cur);
    sk::clip::addItems (m, typed, typed.getName());                                   // PLACE: copy / paste between consoles (SkPlaceClip.h)
    m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetScreen).withMaximumNumColumns (3),
                     [this] (int r) { if (sk::clip::handle (r, typed, typed.getName())) return; if (r > 0) typed.applyPreset (r - 1); });
}

void PrismConsole::timerCallback()
{
    if (typed.copyView (view)) haveView = true;
    { float m8[8]; const int mk = typed.copyMeters (m8); float w8[8]; typed.copyWetMeters (w8); meters.update (m8, mk, w8); }
    t += 1.0f / 30.0f;
    if (pcon::darkSkin)                                                      // the haunting: the glow, the eye, the cracks (about 15 repaints a second)
    {
        sk::slate::haunt().tick (haveView ? juce::jmax (view.inLevel, view.wetLevel) : 0.0f, haveView && view.wetLevel >= 0.98f);
        if ((++hauntTick & 1) == 0) repaint();
    }
    blink = (blink + 1) % 30;
    inSm += (view.inLevel - inSm) * 0.35f;
    if (lastHits >= 0 && view.hits != lastHits) pulses.push_back (0.0f);
    lastHits = view.hits;
    for (auto& a : pulses) a += 1.0f / 30.0f;
    pulses.erase (std::remove_if (pulses.begin(), pulses.end(), [] (float a) { return a > 12.0f; }), pulses.end());
    if (pulses.size() > 10) pulses.erase (pulses.begin());

    for (auto* k : { &prevKey, &nextKey, &bypassKey, &skinKey, &binKey, &licenceKey, &pageKey1, &pageKey2, &thirdKey }) k->refresh();
    if (licenceKey.isVisible() && typed.licensed.load()) licenceKey.setVisible (false);
    for (auto& k : keys) k->refresh();
    for (auto& d : dials) d->refresh();
    for (pcon::Screen* s : { &presetScreen, &mainScreen, &statusScreen, &hexScreen, &timesScreen, &chainScreen }) s->repaint();
    for (auto& x : extraScreens) x->repaint();
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String tx = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != tx) { c.first->text = tx; c.first->repaint(); }
    }
    if (! startPageDone) { startPageDone = true; if (const char* e = std::getenv ("SK_START_PAGE")) setPage (std::atoi (e)); if (std::getenv ("SK_DARK") != nullptr) skinKey.onClick(); if (const char* e = std::getenv ("SK_POP")) openPop (std::atoi (e)); }     // for the screenshot tool
    for (auto* d : lineDials[sel]) d->setAlpha (sel < juce::roundToInt (typed.getParam (pLines)) ? 1.0f : 0.45f);          // a line that is off
}

//==============================================================================
void PrismConsole::paint (juce::Graphics& g)
{
    using namespace pcon;
    const auto b = getLocalBounds().toFloat();
    auto panels = [this] (juce::Graphics& gg)
    {
        cream (gg, { 20, 14, 860, 40 });
        if (page >= 1) { for (const auto& e : extraPanels) if (e.pg == page) { if (e.well) well (gg, e.r); else cream (gg, e.r); } return; }
        cream (gg, { 20, 64, 262, 118 });
        cream (gg, { 20, 190, 262, 162 });
        cream (gg, { 290, 64, 430, 48 });
        cream (gg, { 290, 120, 430, 232 });
        cream (gg, { 728, 64, 152, 140 });
        well (gg, { 728, 212, 152, 140 });
        cream (gg, { 20, 362, 424, 230 });
        cream (gg, { 452, 362, 428, 230 });
    };
    if (darkSkin)
    {
        sk::slate::backdrop (g, b);
        const float sc = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const double nowS = sk::slate::Haunt::now();
        if (! panelCache.isValid() || panelCache.getWidth() != (int) std::ceil (b.getWidth() * sc) || nowS - panelCacheAt > 20.0)
        {
            panelCache = juce::Image (juce::Image::ARGB, (int) std::ceil (b.getWidth() * sc), (int) std::ceil (b.getHeight() * sc), true);
            juce::Graphics ig (panelCache); ig.addTransform (juce::AffineTransform::scale (sc));
            panels (ig); sk::slate::windowNails (ig, b);
            panelCacheAt = nowS;
        }
        g.drawImage (panelCache, b);
    }
    else
    {
        g.setGradientFill (juce::ColourGradient (kBack.brighter (0.08f), b.getCentreX(), 0.0f, kBack.darker (0.4f), b.getCentreX(), b.getBottom(), false));
        g.fillRect (b);
        panels (g);
    }
    if (page >= 1) { for (const auto& c : extraCaps) if (c.pg == page) caption (g, c.t, c.r, kInk); }
    else {
    caption (g, "TIMING . LINE " + juce::String (sel + 1), { 34, 224, 200, 12 }, kInk);
    caption (g, "BLEND", { 740, 215, 100, 12 }, kInk);
    caption (g, "LINES", { 740, 305, 100, 12 }, kInk);
    caption (g, "THE DELAY . LINE " + juce::String (sel + 1), { 466, 367, 260, 14 }, kInk);
    caption (g, "THE ECHO EFFECTS . LINE " + juce::String (sel + 1) + "  (ONLY ON THE ECHOES)", { 34, 367, 380, 14 }, kInk);
    }
    grimoire::credit (g, juce::Rectangle<float> (20.0f, (float) kH - 28.0f, (float) kW - 40.0f, 18.0f), col (0xff8a8272), juce::Justification::centred);
}

//==============================================================================
void PrismConsole::drawStatus (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace pcon;
    const int topo = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pTopology))), md = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pMode)));
    const int n = juce::jlimit (1, 4, juce::roundToInt (typed.getParam (pLines)));
    const float pitch = typed.getParam (pL (sel, lPitch));
    const juce::String ms = haveView ? juce::String (juce::roundToInt (view.lineMs[(size_t) sel])) : juce::String (juce::roundToInt (typed.getParam (pL (sel, lTime))));
    g.setFont (mono (12.0f)); g.setColour (kText);
    g.drawText ("PRISM / " + juce::String (kTopologyNames[topo]).toUpperCase(), r.withTrimmedLeft (14.0f).withHeight (26.0f).translated (0.0f, 6.0f), juce::Justification::centredLeft, false);
    g.setFont (mono (10.5f, false));
    const juce::StringArray lines
    {
        juce::String (">> MODE   ") + juce::String (kModeNames[md]).toUpperCase(),
        juce::String (">> LINE   ") + juce::String (sel + 1) + " OF " + juce::String (n) + "   TIME " + ms + " MS",
        juce::String (">> PITCH  ") + (pitch > 0.0f ? "+" : "") + juce::String (pitch, 1) + " ST  REV " + juce::String (juce::roundToInt (typed.getParam (pL (sel, lReverse)))) + " %"
    };
    for (int i = 0; i < lines.size(); ++i)
        g.drawText (lines[i], r.withTrimmedLeft (14.0f).withTrimmedTop (36.0f + 16.0f * (float) i).withHeight (16.0f), juce::Justification::centredLeft, false);
    float cx = r.getX() + 14.0f;
    if (darkSkin)                                                      // now and then the prompt types a line nobody sent
    {
        const juce::String w = sk::slate::corrupt (sk::slate::haunt().prompt(), 7);
        if (w.isNotEmpty())
        {
            const juce::String tx = ">> " + w; g.setColour (kText); g.setFont (mono (10.5f, false));
            g.drawText (tx, r.withTrimmedLeft (14.0f).withTrimmedTop (36.0f + 16.0f * 3.0f).withHeight (16.0f), juce::Justification::centredLeft, true);
            cx += g.getCurrentFont().getStringWidthFloat (tx) + 3.0f;
        }
    }
    if (blink < 18) { g.setColour (kTextDim); g.fillRect (cx, r.getY() + 36.0f + 16.0f * 3.0f + 3.0f, 7.0f, 11.0f); }
}

void PrismConsole::drawHex (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace pcon;
    const int md = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pMode)));
    const auto c = juce::Point<float> (r.getCentreX(), r.getCentreY() - 2.0f);
    const float R = 28.0f;
    juce::Path hex;
    for (int i = 0; i < 6; ++i)
    {
        const float a = juce::degreesToRadians (30.0f + 60.0f * (float) i);
        const juce::Point<float> p (c.x + std::cos (a) * R * 0.92f, c.y + std::sin (a) * R);
        if (i == 0) hex.startNewSubPath (p); else hex.lineTo (p);
    }
    hex.closeSubPath();
    g.setColour (kText); g.strokePath (hex, juce::PathStrokeType (2.0f, juce::PathStrokeType::mitered));
    g.setFont (mono (20.0f)); g.drawText (juce::String (md + 1).paddedLeft ('0', 2), juce::Rectangle<float> (c.x - 30.0f, c.y - 14.0f, 60.0f, 28.0f), juce::Justification::centred, false);
    if (darkSkin)                                                      // an eye over the number: shut while it is quiet, open while it works; it looks away from the mouse
    {
        const auto ec = juce::Point<float> (r.getRight() - 20.0f, r.getY() + 15.0f);
        juce::Point<float> look (std::sin ((float) sk::slate::haunt().age() * 0.35f) * 0.3f, 0.0f);
        const auto m = hexScreen.getMouseXYRelative().toFloat() - juce::Point<float> (1.5f, 1.5f);
        if (hexScreen.getLocalBounds().expanded (30).contains (m.toInt()))
        {
            const auto d = m - ec; const float len = std::max (1.0f, std::sqrt (d.x * d.x + d.y * d.y));
            look = { -d.x / len, -d.y / len };
        }
        sk::slate::eye (g, ec, 24.0f, sk::slate::haunt().eyeOpen(), look);
    }
}

void PrismConsole::drawLineTimes (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace pcon;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> LINES (MS)", r.withTrimmedLeft (8.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    const int n = haveView ? view.lines : juce::roundToInt (typed.getParam (pLines));
    for (int i = 0; i < 4; ++i)
    {
        const bool on = i < n;
        const float y = r.getY() + 20.0f + 17.0f * (float) i;
        if (i == sel) { g.setColour (kLit.withAlpha (0.18f)); g.fillRoundedRectangle (r.getX() + 2.0f, y, r.getWidth() - 4.0f, 15.0f, 3.0f); }
        g.setColour (kNote[(i * 3 + 3) % 12].withAlpha (on ? 1.0f : 0.25f)); g.fillEllipse (r.getX() + 8.0f, y + 4.0f, 6.0f, 6.0f);
        g.setColour (on ? kText : kTextDim.withAlpha (0.5f)); g.setFont (mono (10.0f));
        g.drawText (juce::String (i + 1) + "  " + (haveView && on ? juce::String (juce::roundToInt (view.lineMs[(size_t) i])) : juce::String ("--")), r.withTrimmedLeft (20.0f).withTrimmedTop (y - r.getY()).withHeight (14.0f), juce::Justification::centredLeft, false);
        if (haveView && on)
        {
            g.setColour (kNote[(i * 3 + 3) % 12].withAlpha (0.8f));
            g.fillRect (r.getRight() - 40.0f, y + 3.0f, 14.0f * juce::jlimit (0.0f, 1.0f, view.lineLevel[(size_t) i] * 2.0f), 5.0f);
        }
        // a blinking < at the end of every row: click the row to choose that line
        if (blink < 18) { g.setColour (i == sel ? kLit : kText.withAlpha (0.9f)); g.setFont (mono (13.0f)); g.drawText ("<", juce::Rectangle<float> (r.getRight() - 22.0f, y - 1.0f, 16.0f, 17.0f), juce::Justification::centred, false); }
    }
}

void PrismConsole::drawChain (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace pcon;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> ON THE ECHOES, ON EVERY PASS", r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    struct Stage { const char* name; bool on; };
    const Stage st[5] = { { "HP", typed.getParam (pL (sel, lHighPass)) > 21.0f }, { "LP", typed.getParam (pL (sel, lLowPass)) < 19990.0f }, { "SAT", typed.getParam (pL (sel, lSat)) > 0.4f },
                          { "DIST", typed.getParam (pL (sel, lDist)) > 0.4f }, { "CRUSH", typed.getParam (pL (sel, lBits)) < 15.95f || typed.getParam (pL (sel, lRate)) > 1.05f } };
    const float w = (r.getWidth() - 20.0f) / 5.0f;
    for (int i = 0; i < 5; ++i)
    {
        const juce::Rectangle<float> b (r.getX() + 10.0f + w * (float) i, r.getY() + 30.0f, w - 6.0f, 22.0f);
        g.setColour (st[i].on ? kLit.withAlpha (0.9f) : kTextDim.withAlpha (0.25f)); g.drawRoundedRectangle (b, 3.0f, 1.2f);
        if (st[i].on) { g.setColour (kLit.withAlpha (0.18f)); g.fillRoundedRectangle (b, 3.0f); }
        g.setColour (st[i].on ? kText : kTextDim.withAlpha (0.6f)); g.setFont (mono (9.0f));
        g.drawText (st[i].name, b, juce::Justification::centred, false);
        if (i < 4) { g.setColour (kTextDim.withAlpha (0.6f)); g.drawText (">", juce::Rectangle<float> (b.getRight() - 2.0f, b.getY(), 8.0f, b.getHeight()), juce::Justification::centred, false); }
    }
    g.setColour (kTextDim); g.setFont (mono (9.0f, false));
    g.drawText ("the dry sound is not touched", r.withTrimmedLeft (10.0f).withTrimmedTop (r.getHeight() - 20.0f), juce::Justification::centredLeft, false);
}

// the main screen: the lines as lanes of light. Time runs to the right; each echo is a node, higher or lower by the pitch it has stepped
// (and coloured by its note), fading with Feedback; a sound you play sends a pulse along every lane at the real speed.
void PrismConsole::drawLanes (juce::Graphics& g, juce::Rectangle<float> scr)
{
    using namespace pcon;
    const int topo = haveView ? view.topology : juce::roundToInt (typed.getParam (pTopology));
    const int n = juce::jlimit (1, 4, haveView ? view.lines : juce::roundToInt (typed.getParam (pLines)));
    const float pitch = typed.getParam (pPitch), fb = haveView ? view.fb : typed.getParam (pFeedback) * 0.01f;
    const bool frozen = haveView ? view.frozen : typed.getParam (pFreeze) > 0.5f;
    const float spread = typed.getParam (pSpread) * 0.01f;

    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> " + juce::String (kTopologyNames[juce::jlimit (0, 3, topo)]).toUpperCase() + " . " + juce::String (kModeNames[juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pMode)))]).toUpperCase(),
                scr.withHeight (26.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    if (darkSkin)
    {
        const auto ttl = ">> " + juce::String (kTopologyNames[juce::jlimit (0, 3, topo)]).toUpperCase() + " . " + juce::String (kModeNames[juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pMode)))]).toUpperCase();
        sk::slate::flickerRune (g, mono (11.0f), ttl, scr.withHeight (26.0f).reduced (12.0f, 0.0f), kScreen);
    }
    const int pi = (int) std::lround ((double) pitch);
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText ((frozen ? juce::String ("HELD") : (pi == 0 && typed.getParam (pMode) < 1.5f ? juce::String ("PLAIN") : (pitch > 0 ? "+" : "") + juce::String (pitch, 1) + " ST PER REPEAT"))
                    + (typed.getParam (pReverse) > 0.5f ? "  .  REVERSED" : ""),
                scr.withHeight (26.0f).reduced (12.0f, 0.0f), juce::Justification::centredRight, false);

    const auto in = scr.reduced (14.0f, 8.0f).withTrimmedTop (26.0f);
    const float nowX = in.getX() + 26.0f;
    // the line times (from the engine when it is running)
    float ms[4];
    for (int i = 0; i < 4; ++i)
        ms[i] = haveView && view.lineMs[(size_t) i] > 5.0f ? view.lineMs[(size_t) i] : typed.getParam (pL (i, lTime));
    float total = 0.0f, longest = 0.0f;
    for (int i = 0; i < n; ++i) { total += ms[i]; longest = juce::jmax (longest, ms[i]); }
    const float span = topo == tCascade ? juce::jmax (1.0f, total * 2.0f) : juce::jmax (1.0f, longest * 4.2f);   // the milliseconds across the screen
    const float pxPerMs = (in.getRight() - nowX - 6.0f) / span;
    const float laneH = in.getHeight() / (float) n;

    // behind the lanes: the live spectrum of the echoes, as Matterize draws it (25 Hz to 20 kHz across the screen), in Temper's amber and mint
    {
        auto fx = [&] (double f) { return in.getX() + in.getWidth() * (float) (std::log (f / sk::SpecAnalyser::kFLo) / std::log (sk::SpecAnalyser::kFHi / sk::SpecAnalyser::kFLo)); };
        for (double f : { 100.0, 1000.0, 10000.0 })
        {
            g.setColour (juce::Colours::white.withAlpha (0.14f)); g.drawLine (fx (f), in.getY(), fx (f), in.getBottom(), 1.0f);
        }
        if (haveView)
        {
            const auto mint = juce::Colour (0xff9fe0b4), amber = juce::Colour (0xffffc46b);
            juce::Path line;
            for (int c = 0; c < sk::SpecAnalyser::kCols; ++c)
            {
                const float x = fx (sk::SpecAnalyser::colHz (c)), y = in.getBottom() - juce::jlimit (0.0f, 1.0f, (view.spec[(size_t) c] + 100.0f) / 92.0f) * in.getHeight();
                if (c == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
            }
            juce::Path fill (line); fill.lineTo (fx (sk::SpecAnalyser::colHz (sk::SpecAnalyser::kCols - 1)), in.getBottom()); fill.lineTo (fx (sk::SpecAnalyser::colHz (0)), in.getBottom()); fill.closeSubPath();
            g.setGradientFill (juce::ColourGradient (mint.withAlpha (0.40f), 0.0f, in.getY(), amber.withAlpha (0.10f), 0.0f, in.getBottom(), false));
            g.fillPath (fill);
            g.setColour (mint.withAlpha (0.9f)); g.strokePath (line, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved));
        }
    }

    // the now line and the time grid
    g.setColour (juce::Colour (0xffe8f0ff).withAlpha (0.75f)); g.drawLine (nowX, in.getY(), nowX, in.getBottom(), 1.5f);
    g.setColour (kTextDim.withAlpha (0.4f));
    for (int k = 1; k <= 4; ++k) g.drawLine (nowX + (in.getRight() - nowX - 6.0f) * (float) k / 4.0f, in.getY(), nowX + (in.getRight() - nowX - 6.0f) * (float) k / 4.0f, in.getBottom(), 1.0f);

    float cum = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float cy = in.getY() + laneH * ((float) i + 0.5f);
        if (i == sel && n > 1) { g.setColour (kLit.withAlpha (0.14f)); g.fillRect (in.getX(), in.getY() + laneH * (float) i, in.getWidth(), laneH); }
        const float pitch = typed.getParam (pL (i, lPitch)), fb = typed.getParam (pL (i, lFeedback)) * 0.01f;     // this line's own
        auto noteOf = [&] (int k) { return (((int) std::lround ((double) k * (double) pitch) % 12) + 12) % 12; };
        auto gainOf = [&] (int k) { return frozen ? 1.0f : std::pow (juce::jlimit (0.0f, 1.0f, fb), (float) k); };
        const auto lane = kNote[(i * 3 + 3) % 12];
        const float bal = haveView ? view.lineBalance[(size_t) i] : 0.0f;
        const float revAmt = haveView ? view.lineReverse[(size_t) i] : 0.0f;
        // the input: a smear of light into the now line, and where this line sits (L to R)
        {
            const float lv = juce::jlimit (0.0f, 1.0f, inSm * 1.4f);
            juce::ColourGradient grad (lane.withAlpha (0.0f), in.getX(), cy, lane.withAlpha (0.45f + 0.55f * lv), nowX, cy, false);
            g.setGradientFill (grad); g.fillRoundedRectangle (in.getX(), cy - 3.0f, nowX - in.getX(), 6.0f, 3.0f);
            g.setColour (lane.withAlpha (0.22f)); g.drawLine (nowX, cy, in.getRight() - 4.0f, cy, 1.0f);   // the lane itself
            g.setColour (kText); g.setFont (mono (9.5f)); g.drawText (juce::String (i + 1), juce::Rectangle<float> (in.getX(), cy - 14.0f, 14.0f, 10.0f), juce::Justification::centred, false);
            g.setColour (lane.withAlpha (0.8f)); g.fillEllipse (in.getX() + 5.0f + 8.0f * (0.5f + 0.5f * bal), cy + 6.0f, 4.0f, 4.0f);
        }
        // the echoes of this line
        const float T = ms[i];
        const int maxK = 14;
        float prevX = nowX, prevY = cy;
        for (int k = 1; k <= maxK; ++k)
        {
            // Cascade: the echo of line i comes after the lines before it, then goes round the whole loop
            const float t = topo == tCascade ? (cum + T) + (float) (k - 1) * total : (float) k * T;
            const float x = nowX + t * pxPerMs;
            if (x > in.getRight() - 4.0f) break;
            const float a = gainOf (topo == tCascade ? k - 1 : k);
            if (a < 0.02f) break;
            const float av = 0.4f + 0.6f * a;            // how bright it is drawn: fading echoes stay easy to see
            const int nk = topo == tCascade ? k - 1 + i + 1 : k;
            float y = cy - juce::jlimit (-1.0f, 1.0f, (float) nk * pitch / 30.0f) * laneH * 0.42f;
            if (topo == tPingPong) y += (k % 2 ? -1.0f : 1.0f) * laneH * 0.12f;
            if (topo == tAdrift) y += std::sin (t * 0.0021f + (float) i * 2.1f + this->t * 0.5f) * laneH * 0.1f;
            const auto c = (pitch == 0.0f && typed.getParam (pMode) < 1.5f) ? lane.interpolatedWith (kNote[0], 0.25f * (float) k / 6.0f) : kNote[noteOf (nk)];
            juce::Path p; p.startNewSubPath (prevX, prevY); p.cubicTo (0.5f * (prevX + x), prevY, 0.5f * (prevX + x), y, x, y);
            g.setColour (c.withAlpha (0.38f * av)); g.strokePath (p, juce::PathStrokeType (7.0f));
            g.setColour (c.withAlpha (juce::jmin (1.0f, 1.15f * av))); g.strokePath (p, juce::PathStrokeType (2.2f));
            const float gr = 6.0f + 8.0f * a;
            juce::ColourGradient glow (c.withAlpha (juce::jmin (1.0f, 1.2f * av)), x, y, c.withAlpha (0.0f), x + gr * 1.8f, y, true);
            g.setGradientFill (glow); g.fillEllipse (x - gr * 1.6f, y - gr * 1.6f, gr * 3.2f, gr * 3.2f);
            // a pulse passing: the node flashes
            float flash = 0.0f;
            for (float age : pulses) flash = juce::jmax (flash, juce::jlimit (0.0f, 1.0f, 1.0f - std::abs (age * 1000.0f - t) / 90.0f));
            g.setColour (juce::Colours::white.withAlpha (juce::jmin (1.0f, 0.7f * av + 0.6f * flash * a))); g.fillEllipse (x - 3.5f - 2.0f * flash, y - 3.5f - 2.0f * flash, 7.0f + 4.0f * flash, 7.0f + 4.0f * flash);
            if (revAmt > 0.05f)
            {
                // a reversed grain: a saw that leans backwards
                const float h = 6.0f * revAmt;
                juce::Path s; s.startNewSubPath (x + 7.0f, y - h); s.lineTo (x + 7.0f, y + h); s.lineTo (x + 12.0f, y - h);
                g.setColour (c.withAlpha (0.9f * av * revAmt)); g.strokePath (s, juce::PathStrokeType (1.4f));
            }
            prevX = x; prevY = y;
        }
        cum += T;
    }
    // a moving cursor for every sound you played
    for (float age : pulses)
    {
        const float x = nowX + age * 1000.0f * pxPerMs;
        if (x < in.getRight()) { g.setColour (kLit.withAlpha (0.35f)); g.drawLine (x, in.getY(), x, in.getBottom(), 1.0f); }
    }
}

//==============================================================================
// page 2: the machinery
void PrismConsole::setPage (int p)
{
    page = p; panelCache = {}; closePop();
    for (auto& e : pageOf) e.c->setVisible (e.page == page);
    if (page == 0) selectLine (sel);
    repaint();
}

pcon::Key* PrismConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param });
    k->lockedFn = [this, param] { return sk::rnd::isLocked (typed, param); };
    k->onLock = [this, param] { sk::rnd::toggleLock (typed, param); };
    return k;
}

// RND: the dials and choice keys on show (whatever page is up, popovers included when open)
std::vector<int> PrismConsole::pageControls()
{
    std::vector<int> out;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& p)
    {
        for (auto* ch : p.getChildren())
        {
            if (! ch->isVisible() || ! ch->isEnabled() || ch == &randKey) continue;
            if (auto* d = dynamic_cast<pcon::Dial*> (ch)) { out.push_back (d->currentIndex()); continue; }
            if (auto* k = dynamic_cast<pcon::Key*> (ch)) { for (auto& ck : cycles) if (ck.first == k) out.push_back (ck.second); continue; }
            walk (*ch);
        }
    };
    walk (*this);
    std::sort (out.begin(), out.end()); out.erase (std::unique (out.begin(), out.end()), out.end());
    return out;
}
void PrismConsole::randomisePage() { randSession.randomise (typed, pageControls()); repaint(); }
void PrismConsole::randMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "Randomise this page");
    m.addItem (2, "Undo the last random", randSession.canUndo());
    m.addItem (3, "Unlock every control on this page");
    m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&randKey), [this] (int r)
    {
        if (r == 1) randomisePage();
        else if (r == 2) randSession.undoLast (typed);
        else if (r == 3) { sk::rnd::unlockAll (typed, pageControls()); repaint(); }
    });
}

pcon::Screen* PrismConsole::extraScreen (juce::Rectangle<int> b, std::function<void (juce::Graphics&, juce::Rectangle<float>)> draw)
{
    auto s = std::make_unique<pcon::Screen>(); s->draw = std::move (draw); s->setBounds (b); addAndMakeVisible (*s); if (building) reg (*s);
    extraScreens.push_back (std::move (s)); return extraScreens.back().get();
}


void PrismConsole::drawTables (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace pcon; using namespace sk::game;
    const int slots = haveView ? view.slots : 2;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> TABLE A . TABLE B . NOW", r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    const auto c = juce::Point<float> (r.getCentreX(), r.getCentreY() + 8.0f); const float R = std::min (r.getWidth() * 0.5f - 24.0f, r.getHeight() * 0.5f - 22.0f);
    const float tt = now();
    g.setColour (kTextDim.withAlpha (0.25f));
    for (float f : { 0.4f, 0.7f, 1.0f }) g.drawEllipse (c.x - R * f, c.y - R * f, R * 2 * f, R * 2 * f, 1.0f);
    g.drawLine (c.x, c.y - R - 8, c.x, c.y + R + 8, 1.0f); g.drawLine (c.x - R - 8, c.y, c.x + R + 8, c.y, 1.0f);
    auto at = [&] (float rad, float deg) { const float a = juce::degreesToRadians (deg); return juce::Point<float> (c.x + std::sin (a) * rad, c.y - std::cos (a) * rad); };
    static const float s8[7] = { -150, -90, -30, 0, 30, 90, 150 }, s6[5] = { -110, -30, 0, 30, 110 }, s2[2] = { -30, 30 };
    const float* sp = slots >= 8 ? s8 : (slots >= 6 ? s6 : s2); const int ns = slots >= 8 ? 7 : (slots >= 6 ? 5 : 2);
    for (int i = 0; i < ns; ++i) { const auto p = at (R, sp[i]); g.setColour (kTextDim.withAlpha (0.7f)); g.fillRoundedRectangle (p.x - 5.0f, p.y - 4.0f, 10.0f, 8.0f, 2.0f); }
    const int n = juce::jlimit (1, 4, juce::roundToInt (typed.getParam (pLines)));
    const float dB = typed.getParam (pBDistance) * 0.01f, bw = haveView ? view.between : 0.0f;
    auto rad = [&] (float d, int) { return R * (0.2f + 0.8f * juce::jlimit (0.0f, 1.0f, d)); };
    for (int i = 0; i < n; ++i)
    {
        const float aA = tableAng (false, i), aB = tableAng (true, i);
        float dd = aB - aA; while (dd > 180.0f) dd -= 360.0f; while (dd < -180.0f) dd += 360.0f;
        // the way from A to B, drawn as a dotted arc
        for (int k = 0; k <= 24; ++k) { const float u = (float) k / 24.0f; const auto p = at (rad (placedDist (i) + (dB - placedDist (i)) * u, i), aA + dd * u); g.setColour (kLineCols[i].withAlpha (0.22f)); g.fillEllipse (p.x - 1.0f, p.y - 1.0f, 2.0f, 2.0f); }
        const auto pa = at (rad (placedDist (i), i), aA), pb = at (rad (dB, i), aB);
        g.setColour (kLineCols[i].withAlpha (0.8f)); g.drawEllipse (pa.x - 6.0f, pa.y - 6.0f, 12.0f, 12.0f, 1.4f);
        g.setColour (kTableB.withAlpha (0.9f)); g.drawRect (pb.x - 5.5f, pb.y - 5.5f, 11.0f, 11.0f, 1.4f);
        const float ang = placedAng (i), lvl = haveView ? juce::jlimit (0.0f, 1.0f, view.lineLevel[(size_t) i]) : 0.3f, dN = haveView ? view.lineDist[(size_t) i] : placedDist (i);
        const auto p = at (rad (dN, i), ang);
        if (haveView && std::abs (view.lineAngle[(size_t) i] - ang) > 1.5f)                       // the Echo Path turns the line round on top of its place: the ghost is where it sounds now
        {
            const auto gh = at (rad (dN, i), view.lineAngle[(size_t) i]);
            g.setColour (kLineCols[i].withAlpha (0.25f)); g.drawLine (p.x, p.y, gh.x, gh.y, 1.0f);
            g.setColour (kLineCols[i].withAlpha (0.55f)); g.drawEllipse (gh.x - 5.0f, gh.y - 5.0f, 10.0f, 10.0f, 1.4f);
        }
        sk::slate::halo (g, p, 12.0f, kLineCols[i], 0.25f + 0.4f * lvl);
        g.setColour (kLineCols[i]); g.fillEllipse (p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f);
        g.setColour (juce::Colour (0xff0c0d10)); g.setFont (mono (7.5f)); g.drawText (juce::String (i + 1), juce::Rectangle<float> (p.x - 6.0f, p.y - 5.0f, 12.0f, 10.0f), juce::Justification::centred, false);
    }
    // the magic trail: six notes on the outer ring, each a spark that glows while it rings
    if (haveView)
        for (int k = 0; k < 6; ++k)
        {
            const float l = view.trailLvl[(size_t) k], ang = view.trailAng[(size_t) k];
            if (l < 0.02f) continue;
            for (int tr = 5; tr >= 0; --tr) { const auto q = at (R + 10.0f, ang - 5.0f * (float) tr * (typed.getParam (pTrailSpin) >= 0.0f ? 1.0f : -1.0f)); g.setColour (kText.withAlpha (l * 0.5f * (1.0f - (float) tr / 6.0f))); g.fillEllipse (q.x - 2.0f, q.y - 2.0f, 4.0f, 4.0f); }
            const auto q = at (R + 10.0f, ang); const float sz = 3.0f + 4.0f * l * (0.8f + 0.2f * std::sin (tt * 14.0f + (float) k));
            g.setColour (kText.withAlpha (0.4f + 0.6f * l)); g.drawLine (q.x - sz, q.y, q.x + sz, q.y, 1.2f); g.drawLine (q.x, q.y - sz, q.x, q.y + sz, 1.2f);
        }
    g.setColour (kText); g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
    g.setFont (mono (8.5f)); g.setColour (kTextDim);
    g.drawText ("BETWEEN " + juce::String (juce::roundToInt (bw * 100.0f)) + "%", r.withTrimmedTop (r.getHeight() - 14.0f).withTrimmedLeft (10.0f), juce::Justification::centredLeft, false);
    g.setColour (kLineCols[0]); g.drawText ("O A", r.withTrimmedTop (r.getHeight() - 14.0f).withTrimmedRight (46.0f), juce::Justification::centredRight, false);
    g.setColour (kTableB); g.drawText ("[] B", r.withTrimmedTop (r.getHeight() - 14.0f).withTrimmedRight (8.0f), juce::Justification::centredRight, false);
}

void PrismConsole::drawEchoMap (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace pcon; using namespace sk::game;
    titleT<PStyle> (g, r, "THE ECHOES . TIME ACROSS, ANGLE UP");
    const auto a = r.reduced (14.0f, 30.0f).withTrimmedBottom (14.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    gridT<PStyle> (g, a, 8, 4);
    const int n = juce::jlimit (1, 4, juce::roundToInt (typed.getParam (pLines)));
    float tmax = 1000.0f; if (haveView) for (int i = 0; i < n; ++i) tmax = std::max (tmax, view.lineMs[(size_t) i] * 5.0f);
    tmax = std::min (8000.0f, tmax);
    g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawText ("FRONT", a.withHeight (10.0f).translated (3.0f, a.getHeight() * 0.5f - 5.0f), juce::Justification::centredLeft, false);
    g.drawText ("0", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
    g.drawText (juce::String (juce::roundToInt (tmax)) + " MS", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredRight, false);
    const float play = std::fmod (now() * 0.5f, 1.0f);
    g.setColour (kText.withAlpha (0.3f)); g.fillRect (a.getX() + a.getWidth() * play - 0.5f, a.getY(), 1.0f, a.getHeight());
    for (int i = 0; i < n; ++i)
    {
        const float ms = haveView ? view.lineMs[(size_t) i] : typed.getParam (pL (i, lTime)), fb = typed.getParam (pL (i, lFeedback)) * 0.01f;
        const float ang = haveView ? view.effAngle[(size_t) i] : tableAng (false, i), y = a.getBottom() - a.getHeight() * (ang + 180.0f) / 360.0f;
        float lv = 1.0f;
        for (int k = 1; k * ms <= tmax && k < 40; ++k)
        {
            lv *= std::max (0.05f, fb); const float x = a.getX() + a.getWidth() * (float) k * ms / tmax;
            const float hit = std::exp (-std::abs (x - (a.getX() + a.getWidth() * play)) * 0.06f);
            g.setColour (kLineCols[i].withAlpha (0.25f + 0.6f * lv)); const float rr = 2.0f + 5.0f * lv + 2.5f * hit; g.fillEllipse (x - rr, y - rr, rr * 2.0f, rr * 2.0f);
            if (lv < 0.02f) break;
        }
    }
}

void PrismConsole::drawRoom (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace pcon;
    const auto lit = darkSkin ? sk::slate::emberHi : kLit;
    const int slots = haveView ? view.slots : 2;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> " + juce::String (slots >= 8 ? "7.1" : (slots >= 6 ? "5.1" : (slots == 1 ? "MONO" : "STEREO"))) + " ROOM . " + juce::String (prm::kPathNames[juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pPath)))]).toUpperCase(), r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    const auto c = juce::Point<float> (r.getCentreX(), r.getCentreY() + 8.0f); const float R = std::min (r.getWidth() * 0.5f - 24.0f, r.getHeight() * 0.5f - 22.0f);
    g.setColour (kTextDim.withAlpha (0.25f));
    for (float f : { 0.4f, 0.7f, 1.0f }) g.drawEllipse (c.x - R * f, c.y - R * f, R * 2 * f, R * 2 * f, 1.0f);
    g.drawLine (c.x, c.y - R - 8, c.x, c.y + R + 8, 1.0f); g.drawLine (c.x - R - 8, c.y, c.x + R + 8, c.y, 1.0f);
    auto at = [&] (float rad, float deg) { const float a = juce::degreesToRadians (deg); return juce::Point<float> (c.x + std::sin (a) * rad, c.y - std::cos (a) * rad); };
    struct Sp { float a; const char* n; };
    std::vector<Sp> sp;
    if (slots >= 8) sp = { { -150, "Lsr" }, { -90, "Ls" }, { -30, "L" }, { 0, "C" }, { 30, "R" }, { 90, "Rs" }, { 150, "Rsr" } };
    else if (slots >= 6) sp = { { -110, "Ls" }, { -30, "L" }, { 0, "C" }, { 30, "R" }, { 110, "Rs" } };
    else sp = { { -30, "L" }, { 30, "R" } };
    for (const auto& s : sp)
    {
        const auto p = at (R, s.a);
        g.setColour (juce::Colour (0xff14161a)); g.fillRoundedRectangle (p.x - 11.0f, p.y - 8.0f, 22.0f, 16.0f, 3.0f);
        g.setColour (lit.withAlpha (0.6f)); g.drawRoundedRectangle (p.x - 11.0f, p.y - 8.0f, 22.0f, 16.0f, 3.0f, 1.2f);
        g.setFont (mono (8.5f)); g.setColour (kText); g.drawText (s.n, juce::Rectangle<float> (p.x - 11.0f, p.y - 8.0f, 22.0f, 16.0f), juce::Justification::centred, false);
    }
    const int n = juce::jlimit (1, 4, juce::roundToInt (typed.getParam (pLines)));
    static const juce::Colour cols[4] = { juce::Colour (0xffff9bb8), juce::Colour (0xff8fd1ff), juce::Colour (0xff9be88a), juce::Colour (0xffffc46b) };
    for (int i = 0; i < n; ++i)
    {
        const float ang = placedAng (i), lvl = haveView ? juce::jlimit (0.0f, 1.0f, view.lineLevel[(size_t) i]) : 0.3f, rr = R * (0.2f + 0.8f * juce::jlimit (0.0f, 1.0f, placedDist (i)));
        const auto p = at (rr, ang);
        if (haveView && std::abs (view.lineAngle[(size_t) i] - ang) > 1.5f)                       // the Echo Path moves it round the room on top of its place: the ring is where it sounds now
        {
            const auto gh = at (rr, view.lineAngle[(size_t) i]);
            g.setColour (cols[i].withAlpha (0.25f)); g.drawLine (p.x, p.y, gh.x, gh.y, 1.0f);
            g.setColour (cols[i].withAlpha (0.55f)); g.drawEllipse (gh.x - 5.0f, gh.y - 5.0f, 10.0f, 10.0f, 1.4f);
        }
        sk::slate::halo (g, p, 12.0f, cols[i], 0.25f + 0.4f * lvl);
        g.setColour (cols[i]); g.fillEllipse (p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f);
        g.setColour (juce::Colour (0xff0c0d10)); g.setFont (mono (7.5f)); g.drawText (juce::String (i + 1), juce::Rectangle<float> (p.x - 6.0f, p.y - 5.0f, 12.0f, 10.0f), juce::Justification::centred, false);
    }
    g.setColour (kText); g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
}

// the game band: the game dial (top left), THE GAME SENDS with SYNC / SWEEP / sweep time, the shared Distance and its track link (y 64 to 190, as on every console)
sk::band::Look PrismConsole::bandLook() const
{
    sk::band::Look lk; lk.text = pcon::kText; lk.dim = pcon::kTextDim; lk.lit = pcon::darkSkin ? sk::slate::emberHi : pcon::kLit; lk.grid = pcon::kTextDim.withAlpha (0.22f);
    lk.font = [] (float hh, bool b) { return pcon::mono (hh, b); }; return lk;
}
void PrismConsole::gameBand (int param, const juce::String& name)
{
    extraPanels.push_back ({ juce::Rectangle<float> (20, 64, 128, 126), false, 2 }); extraCaps.push_back ({ "THE GAME DIAL", { 32, 68, 112, 14 }, 2 });
    dial (param, name, { 26, 84, 116, 102 });
    extraPanels.push_back ({ juce::Rectangle<float> (156, 64, 588, 126), false, 2 });
    bandWatch = std::make_unique<sk::band::Watch> (typed, param); bandName = name;
    auto* sc = extraScreen ({ 164, 72, 572, 110 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::band::draw (g, r, *bandWatch, typed, bandName, bandLook()); });
    key ("SYNC", { 304, 154, 52, 22 }, 9.5f, [this] { return bandWatch->isSynced(); }, [this] { bandWatch->setSynced (! bandWatch->isSynced()); repaint(); },
         "SYNC on: one round of SWEEP lasts bars of the host's tempo and follows the song while it plays. Off: seconds.");
    bandSlider = std::make_unique<sk::band::Slider> (*bandWatch, bandLook());
    bandSlider->setBounds (362, 156, 220, 18); addAndMakeVisible (*bandSlider); reg (*bandSlider);
    key ("SWEEP", { 588, 154, 62, 22 }, 9.5f, [this] { return bandWatch->isSweeping(); }, [this] { bandWatch->toggleSweep(); },
         "The game dial moves up and down by itself, one round in the time beside it: hear the whole range while you set the rest. Off puts the dial back.");
    bandTime = std::make_unique<sk::band::TimeSlider> (*bandWatch, bandLook());
    bandTime->setBounds (656, 154, 72, 22); addAndMakeVisible (*bandTime); reg (*bandTime);
    bandWatch->onTick = [this, sc] { if (sc->isShowing()) { sc->repaint(); bandSlider->repaint(); bandTime->repaint(); } };
    if (typed.gameDistanceParam() >= 0)
    {
        extraPanels.push_back ({ juce::Rectangle<float> (752, 64, 128, 126), false, 2 }); extraCaps.push_back ({ "DISTANCE", { 764, 68, 112, 14 }, 2 });
        dial (typed.gameDistanceParam(), "Distance", { 758, 82, 116, 84 });
        key ("TRACK LINK", { 762, 168, 108, 16 }, 8.0f, [this] { auto* f = typed.distanceLink(); return f != nullptr && f->isOn(); },
             [this] { auto* f = typed.distanceLink(); if (f != nullptr) typed.setDistanceLink (! f->isOn()); }, sk::band::distanceTip());
    }
}
