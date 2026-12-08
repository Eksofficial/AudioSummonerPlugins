#include "TemperEditor.h"
#include <algorithm>
#include <cmath>

using namespace tpr;

namespace tcon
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

    //==========================================================================
    void Key::paint (juce::Graphics& g)
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = isOn && isOn();
        if (screenStyle) { sk::slate::screenKey (g, b, text, font, on, over, down, lit, kScreen); return; }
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

    //==========================================================================
    Dial::Dial (sk::SkProcessorBase& p, int idx, juce::String lbl) : proc (p), index (idx), label (std::move (lbl))
    {
        prm = proc.state->getParameter (proc.info (idx).id);
        setTooltip (proc.paramHelp (idx));
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }
    float Dial::norm() const { return prm != nullptr ? prm->convertTo0to1 (proc.getParam (index)) : 0.0f; }
    void Dial::setNorm (float n) { if (prm != nullptr) prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, n)); }
    void Dial::mouseDown (const juce::MouseEvent&) { if (prm == nullptr) return; dragging = true; startNorm = norm(); prm->beginChangeGesture(); }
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
        // slate ticks: top and the two ends of the sweep
        g.setColour (kTick);
        for (float t : { 0.0f, 0.5f, 1.0f })
        {
            const auto d = dir (t);
            g.drawLine (cx + d.x * R * 0.84f, cy + d.y * R * 0.84f, cx + d.x * R * 1.04f, cy + d.y * R * 1.04f, 2.2f);
        }
        // the black ring, and the orange arc of the value on it
        g.setColour (kRing); g.drawEllipse (cx - ringR, cy - ringR, ringR * 2.0f, ringR * 2.0f, ringW);
        if (n > 0.002f)
        {
            juce::Path arc;
            arc.addCentredArc (cx, cy, ringR, ringR, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (-135.0f + 270.0f * n), true);
            g.setColour (col (0xffee8f2e)); g.strokePath (arc, juce::PathStrokeType (ringW * 0.8f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        }
        // the soft white cap, standing on its own shadow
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

    //==========================================================================
    Segment::Segment (sk::SkProcessorBase& p, int idx, const std::vector<juce::String>& names, bool vert, juce::Colour lit)
        : proc (p), index (idx), vertical (vert)
    {
        const bool toggle = p.info (idx).kind == 1;
        for (size_t i = 0; i < names.size(); ++i)
        {
            auto k = std::make_unique<Key> (names[i]);
            k->lit = lit; k->font = 10.5f;
            const int v = (int) i;
            k->isOn = [this, toggle, v] { return toggle ? proc.getParam (index) > 0.5f : juce::roundToInt (proc.getParam (index)) == v; };
            k->onClick = [this, toggle, v]
            {
                proc.setParamFromUi (index, toggle ? (proc.getParam (index) > 0.5f ? 0.0f : 1.0f) : (float) v);
            };
            k->setTooltip (p.paramHelp (idx));
            addAndMakeVisible (*k);
            keys.push_back (std::move (k));
        }
    }
    void Segment::resized()
    {
        const int n = (int) keys.size();
        if (n == 0) return;
        for (int i = 0; i < n; ++i)
            keys[(size_t) i]->setBounds (vertical ? juce::Rectangle<int> (0, i * getHeight() / n, getWidth(), getHeight() / n)
                                                  : juce::Rectangle<int> (i * getWidth() / n, 0, getWidth() / n, getHeight()));
    }

    //==========================================================================
    void Screen::paint (juce::Graphics& g)
    {
        const auto b = getLocalBounds().toFloat();
        const float rad = juce::jmin (11.0f, b.getHeight() * 0.35f);
        g.setColour (darkSkin ? sk::slate::line : col (0xff0a0d0c)); g.fillRoundedRectangle (b, rad);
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
namespace
{
    void temperPalette()
    {
        skc::grimoireAccent() = { juce::Colour (0xffffe6a8), juce::Colour (0xfffff4d0), juce::Colour (0xffd8d2c4), juce::Colour (0xffffd98a) };
        auto& P = sk::rite::pal();
        P.bg = tcon::kScreen; P.panel = juce::Colour (0xff232826); P.line = juce::Colour (0xff6f7a73);
        P.ink = tcon::kText; P.dim = tcon::kTextDim; P.accent = juce::Colour (0xffffd98a); P.accent2 = tcon::kText; P.glow = juce::Colour (0xffffe6a8);
    }

    const char* const kModeNote[kNumModes] =
    {
        ">> TRANSIENT SPLIT\n   hits go to one stream,\n   the tones and the tail\n   to the other. Tilt moves\n   the cut, Decay is how long\n   a hit counts as a hit.",
        ">> FREQ SPLIT\n   the spectrum is cut in\n   bands that are dealt out\n   to four streams in turn.\n   Splits sets how many bands,\n   Spin turns them round.",
        "",
        "",
    };
}

juce::AudioProcessorEditor* TemperTraits::createEditor (sk::SkProcessorBase& p)
{
    temperPalette();
    auto content = std::make_unique<TemperConsole> (static_cast<TemperProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), TemperConsole::kW, TemperConsole::kH, 0.7f);
}

//==============================================================================
struct TStyle
{
    static juce::Colour lit() { return tcon::kLit; }
    static juce::Colour text() { return tcon::kText; }
    static juce::Colour dim() { return tcon::kTextDim; }
    static juce::Font font (float s) { return tcon::mono (s); }
};

TemperConsole::TemperConsole (TemperProcessor& p)
    : typed (p), sound (p, Dsp::kMaxSeconds),
      set (p, "Temper", [] (const sk::rite::TakeSet<TemperProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<TemperProcessor>::Out& out)
      {
          // the sound, at the plugin's rate
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const int srcLen = juce::jmin ((int) s.meta[2], (int) s.audio.size());
          const int len = juce::jmax (1, (int) (srcLen / ratio));
          std::vector<float> rs ((size_t) len);
          sk::resampleSinc (s.audio.data(), srcLen, ratio, rs.data(), len);
          const bool all = s.params[(size_t) pExport] > 0.5f;
          const int cur = juce::jlimit (0, kNumModes - 1, juce::roundToInt (s.params[(size_t) pMode]));
          for (int mode = 0; mode < kNumModes; ++mode)
          {
              if (! all && mode != cur) continue;
              for (int st = 0; st < kStreamCount[mode]; ++st)
              {
                  // one stream alone: a private engine with only that stream soloed at 0 dB, straight to the output
                  auto q = s.params;
                  q[(size_t) pMode] = (float) mode; q[(size_t) pMix] = 100.0f;
                  for (int k = 0; k < kStreams; ++k)
                  {
                      q[(size_t) streamParam (k, fGain)] = 0.0f; q[(size_t) streamParam (k, fPan)] = 0.0f; q[(size_t) streamParam (k, fMute)] = 0.0f;
                      q[(size_t) streamParam (k, fSolo)] = k == st ? 1.0f : 0.0f;
                  }
                  auto d = std::make_unique<Dsp>();
                  d->prepare (s.rate);
                  d->setParams (q.data());
                  const int lat = d->getLatencySamples();
                  const int N = len + lat;
                  std::vector<float> v; v.reserve ((size_t) len);
                  double o[8];
                  for (int i = 0; i < N; ++i)
                  {
                      if ((i & 1023) == 0 && cancel.load()) return false;
                      const double x = i < len ? (double) rs[(size_t) i] : 0.0;
                      d->process (x, x, o);
                      if (i >= lat) v.push_back ((float) o[0]);
                  }
                  const size_t end = v.size(), fade = juce::jmin (end, (size_t) (0.005 * s.rate));
                  for (size_t i = 0; i < fade; ++i) v[end - 1 - i] *= (float) i / (float) fade;
                  const juce::String name = juce::String (kStreamNames[mode][st]);
                  out.labels.push_back (all ? juce::String (kModeNames[mode]) + " " + name : name);
                  out.L.push_back (std::move (v));
              }
          }
          return ! out.L.empty();
      })
{
    using namespace tcon;
    typed.recheckLicense();
    tcon::applySkin (typed.state->state.getProperty ("darkSkin", false));
    skc::applyStyle();
    lnf.refresh();
    setLookAndFeel (&lnf);
    setSize (kW, kH);
    setWantsKeyboardFocus (false);

    // ---- header
    brand.dynamic = false;
    brand.draw = [] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (kText); g.setFont (mono (17.0f)); g.drawText ("TEMPER", r.withTrimmedLeft (12.0f).withTrimmedBottom (8.0f), juce::Justification::centredLeft, false);
        g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText ("SPECTRAL SPLITTER", r.withTrimmedLeft (13.0f).withTrimmedTop (r.getHeight() - 11.0f), juce::Justification::centredLeft, false);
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

    licenceKey.text = "ENTER KEY"; licenceKey.font = 10.5f; licenceKey.lit = kRed;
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
    skinKey.setTooltip ("Switch between the cream console and the dark one. Remembered with the session.");
    skinKey.onClick = [this]
    {
        applySkin (! darkSkin);
        sk::slate::haunt().open(); panelCache = {};
        typed.state->state.setProperty ("darkSkin", darkSkin, nullptr);
        skinKey.text = darkSkin ? "LIGHT" : "DARK";
        repaint();
    };
    addAndMakeVisible (skinKey);

    helpButton.accent = [] { return kLit; };
    helpButton.ink = [] { return kText; };
    helpButton.edge = [] { return kInkDim; };
    helpButton.fill = [] { return kScreen; };
    addAndMakeVisible (helpButton);

    // ---- the main screen, the modes
    mainScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawSpectrum (g, r); if (darkSkin) sk::slate::cracks (g, r); };
    addAndMakeVisible (mainScreen);
    for (int i = 0; i < kNumModes; ++i)
    {
        auto k = std::make_unique<Key> (juce::String (kModeNames[i]).toUpperCase());
        k->font = 12.0f;
        k->isOn = [this, i] { return mode() == i; };
        k->onClick = [this, i] { typed.setParamFromUi (pMode, (float) i); };
        k->setTooltip (typed.paramHelp (pMode));
        addAndMakeVisible (*k);
        modeKeys[(size_t) i] = std::move (k);
    }
    statusScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawStatus (g, r); };
    hexScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawHex (g, r); };
    exportScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawExportScreen (g, r); };
    addAndMakeVisible (statusScreen); addAndMakeVisible (hexScreen); addAndMakeVisible (exportScreen);

    // ---- the export unit
    armKey.text = "ARM INPUT"; armKey.font = 11.5f; armKey.lit = kRed;
    armKey.isOn = [this] { return haveView && (view.armed || view.recording); };
    armKey.onClick = [this] { typed.sendCommand (0); };
    armKey.setTooltip ("Arm, then play a sound on the track (or drop a file on the screen): it is kept, and the chip below gives you its streams as separate files.");
    addAndMakeVisible (armKey);
    chip.monoFace = true; chip.readyText = "DRAG THE STREAMS";
    chip.busyText = "RENDERING...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return sound.seconds() > 0.0f && set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag the files into your DAW or game project: every stream of the mode you are in (or of all four modes, see Export) as its own mono file. Right-click to save a copy.");
    addAndMakeVisible (chip);
    exportSeg = std::make_unique<Segment> (typed, pExport, std::vector<juce::String> { "THIS MODE", "ALL FOUR" }, false);
    qualitySeg = std::make_unique<Segment> (typed, pQuality, std::vector<juce::String> { "FAST", "NORM", "FINE" }, false);
    addAndMakeVisible (*exportSeg); addAndMakeVisible (*qualitySeg);
    mixDial = std::make_unique<Dial> (typed, pMix, "Mix"); outDial = std::make_unique<Dial> (typed, pOutput, "Output");
    addAndMakeVisible (*mixDial); addAndMakeVisible (*outDial);

    // ---- the split: the dials of every mode (only the chosen mode's are shown)
    auto dial = [this] (int m, int slot, int param, const char* label)
    {
        Cell c; c.mode = m; c.slot = slot;
        auto d = std::make_unique<Dial> (typed, param, label);
        auto* raw = d.get();
        c.refresh = [raw] { raw->refresh(); };
        c.comp = std::move (d);
        addChildComponent (*c.comp);
        cells.push_back (std::move (c));
    };
    auto seg = [this] (int m, int slot, int param, std::vector<juce::String> names, bool vertical)
    {
        Cell c; c.mode = m; c.slot = slot;
        auto s = std::make_unique<Segment> (typed, param, names, vertical);
        auto* raw = s.get();
        c.refresh = [raw] { raw->refresh(); };
        c.comp = std::move (s);
        addChildComponent (*c.comp);
        cells.push_back (std::move (c));
    };
    dial (mTransient, 0, pTrTilt, "Tilt"); dial (mTransient, 1, pTrDecay, "Decay"); dial (mTransient, 2, pTrSmooth, "Smoothing");
    dial (mFreq, 0, pFqSplits, "Splits"); dial (mFreq, 1, pFqNudge, "Nudge"); dial (mFreq, 2, pFqSpin, "Spin");
    dial (mLoud, 0, pLdLoud, "Loud level"); dial (mLoud, 1, pLdQuiet, "Quiet level"); dial (mLoud, 2, pLdRise, "Rise");
    dial (mLoud, 3, pLdFall, "Fall"); dial (mLoud, 4, pLdTilt, "Tilt"); seg (mLoud, 5, pLdRel, { "RELATIVE" }, false);
    dial (mHarmonic, 0, pHaLow, "Low"); dial (mHarmonic, 1, pHaHigh, "High"); seg (mHarmonic, 2, pHaGroups, { "EVERY 2ND", "EVERY 3RD", "FUNDAMENTAL" }, true);
    dial (mHarmonic, 3, pHaSens, "Sensitivity"); dial (mHarmonic, 4, pHaTilt, "Tilt"); dial (mHarmonic, 5, pHaThresh, "Threshold");

    modeNote.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (kText); g.setFont (mono (10.5f, false));
        g.drawFittedText (kModeNote[mode()], r.reduced (12.0f, 8.0f).toNearestInt(), juce::Justification::topLeft, 8, 1.0f);
    };
    modeNote.dynamic = false;
    addChildComponent (modeNote);

    // ---- the streams
    for (int s = 0; s < kStreams; ++s)
    {
        auto& st = strips[(size_t) s];
        st.name.draw = [this, s] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            g.setColour (kStream[s]); g.fillEllipse (r.getX() + 7.0f, r.getCentreY() - 3.5f, 7.0f, 7.0f);
            g.setColour (kText); g.setFont (mono (10.0f));
            g.drawText (juce::String (s + 1).paddedLeft ('0', 2) + " " + juce::String (kStreamNames[mode()][s]).toUpperCase(), r.withTrimmedLeft (19.0f), juce::Justification::centredLeft, true);
        };
        st.meter.draw = [this, s] (juce::Graphics& g, juce::Rectangle<float> r) { drawMeter (g, r, s); };
        st.gain = std::make_unique<Dial> (typed, streamParam (s, fGain), "Gain");
        st.pan = std::make_unique<Dial> (typed, streamParam (s, fPan), "Pan");
        st.mute.text = "M"; st.solo.text = "S";
        st.mute.lit = kRed; st.solo.lit = kLit;
        st.mute.isOn = [this, s] { return typed.getParam (streamParam (s, fMute)) > 0.5f; };
        st.solo.isOn = [this, s] { return typed.getParam (streamParam (s, fSolo)) > 0.5f; };
        st.mute.onClick = [this, s] { flip (typed.info (streamParam (s, fMute)).id); };
        st.solo.onClick = [this, s] { flip (typed.info (streamParam (s, fSolo)).id); };
        st.mute.setTooltip (typed.paramHelp (streamParam (s, fMute))); st.solo.setTooltip (typed.paramHelp (streamParam (s, fSolo)));
        for (juce::Component* c : { (juce::Component*) &st.name, (juce::Component*) &st.meter, (juce::Component*) st.gain.get(), (juce::Component*) st.pan.get(),
                                    (juce::Component*) &st.mute, (juce::Component*) &st.solo })
            addAndMakeVisible (c);
    }

    // ---- places
    brand.setBounds (30, 19, 170, 30);
    prevKey.setBounds (214, 20, 34, 28); presetScreen.setBounds (252, 19, 176, 30); nextKey.setBounds (432, 20, 34, 28);
    pageKey1.text = "MAIN"; pageKey2.text = "EXTRAS"; pageKey1.font = pageKey2.font = 9.0f;
    pageKey1.isOn = [this] { return page == 0; }; pageKey2.isOn = [this] { return page == 1; };
    pageKey1.onClick = [this] { setPage (0); }; pageKey2.onClick = [this] { setPage (1); };
    pageKey1.setTooltip ("The main page."); pageKey2.setTooltip ("The extras page: the streams placed in a surround room, each stream to its own output pair, and the analysis settings. Saved with the preset.");
    pageKey1.setBounds (472, 20, 44, 28); pageKey2.setBounds (518, 20, 56, 28);
    addAndMakeVisible (pageKey1); addAndMakeVisible (pageKey2);
    thirdKey.text = "GAME"; thirdKey.font = 8.5f; thirdKey.screenStyle = true; thirdKey.isOn = [this] { return page == 2; }; thirdKey.onClick = [this] { setPage (2); };
    thirdKey.setTooltip ("The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    thirdKey.setBounds (144, 21, 52, 16); addAndMakeVisible (thirdKey);                    // in the title screen, top right
    helpButton.setBounds (592, 21, 26, 26);
    licenceKey.setBounds (632, 20, 96, 28);
    skinKey.setBounds (734, 20, 50, 28);
    bypassKey.setBounds (790, 20, 80, 28);

    statusScreen.setBounds (28, 72, 246, 102);
    exportScreen.setBounds (28, 198, 246, 54);
    armKey.setBounds (28, 258, 246, 26);
    chip.setBounds (28, 288, 246, 26);
    exportSeg->setBounds (28, 320, 246, 24);

    mainScreen.setBounds (298, 72, 414, 216);
    for (int i = 0; i < kNumModes; ++i) modeKeys[(size_t) i]->setBounds (298 + i * 105, 310, 98, 36);

    hexScreen.setBounds (736, 72, 136, 124);
    mixDial->setBounds (736, 228, 68, 70); outDial->setBounds (804, 228, 68, 70);
    qualitySeg->setBounds (736, 316, 136, 26);

    for (int s = 0; s < kStreams; ++s)
    {
        const int x = 460 + s * 104;
        auto& st = strips[(size_t) s];
        st.name.setBounds (x, 384, 100, 20);
        st.meter.setBounds (x + 4, 410, 16, 142);
        st.gain->setBounds (x + 26, 408, 70, 70);
        st.pan->setBounds (x + 26, 480, 70, 70);
        st.mute.setBounds (x + 4, 558, 46, 24); st.solo.setBounds (x + 54, 558, 46, 24);
    }
    modeNote.setBounds (28, 484, 408, 100);

    for (auto& c : cells)
    {
        const int col = c.slot % 3, row = c.slot / 3;
        const int x = 28 + col * 136, y = 386 + row * 94;
        if (dynamic_cast<Segment*> (c.comp.get()) != nullptr)
            c.comp->setBounds (x + 4, y + (c.mode == mHarmonic ? 6 : 28), 128, c.mode == mHarmonic ? 78 : 30);
        else
            c.comp->setBounds (x + 18, y + 2, 100, 84);
    }

    setMode (mode());
    sk::slate::haunt().open();
    startTimerHz (30);
    // =========================================================================
    // PAGE 2: the streams in the room, where each stream goes, the analysis, the masks
    for (auto* c : getChildren())                                         // everything made so far is page 1 (except the header)
        if (c != &brand && c != &presetScreen && c != &prevKey && c != &nextKey && c != &helpButton && c != &licenceKey && c != &skinKey && c != &bypassKey && c != &pageKey1 && c != &pageKey2 && c != &thirdKey)
            pageOf.push_back ({ c, 0 });
    // the share-of-each-stream screen that sat at the bottom showed what the shared spectrum graph above now shows: the analysis panel takes the room it freed, the outputs go along the bottom
    extraPanels = { { { 20, 64, 500, 346 } }, { { 528, 64, 352, 346 } }, { { 20, 420, 860, 198 } } };
    extraCaps = { { "WHERE THE STREAMS SIT", { 34, 69, 260, 14 } }, { "ANALYSIS", { 542, 69, 200, 14 } }, { "STREAM OUTPUTS", { 34, 425, 360, 14 } } };
    xScreen ({ 28, 88, 290, 318 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawRoom (g, r); });
    cycleKey (pMotion, { 326, 90, 186, 24 });
    xDial (pDistance, "Distance", { 326, 118, 92, 58 }); xDial (pMotionRate, "Rate", { 420, 118, 92, 58 }); xDial (pRearLvl, "Rear", { 326, 178, 92, 58 });
    for (int sIx = 0; sIx < kStreams; ++sIx) xDial (pAngle0 + sIx, "Angle " + juce::String (sIx + 1), { 326 + (sIx % 2) * 94, 240 + (sIx / 2) * 60, 92, 58 });
    xScreen ({ 420, 178, 92, 58 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { g.setColour (tcon::kTextDim); g.setFont (tcon::mono (8.0f)); g.drawFittedText (juce::String (haveView && view.slots >= 6 ? "Surround" : "Stereo: use Pan"), r.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 3); });
    xScreen ({ 326, 362, 186, 44 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { g.setColour (tcon::kTextDim); g.setFont (tcon::mono (8.0f)); g.drawFittedText ("The split is taken from the left and right of the track; the other channels pass through at Mix below 100.", r.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 4); });
    cycleKey (pOverlap, { 536, 90, 164, 28 }); cycleKey (pEdge, { 708, 90, 164, 28 });
    xDial (pShareMs, "Share ms", { 538, 126, 108, 96 }); xDial (pBinSmooth, "Freq smooth", { 650, 126, 108, 96 }); xDial (pBleed, "Bleed", { 762, 126, 108, 96 });
    xScreen ({ 536, 228, 336, 176 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (tcon::kTextDim); g.setFont (tcon::mono (9.0f, false));
        g.drawFittedText ("Smoothing steadies the masks, which stops the warble when streams are soloed; Edge shapes them; Bleed lets the streams share.\n\nFREQ SMOOTH: " + typed.paramHelp (pBinSmooth) + "\n\nBLEED: " + typed.paramHelp (pBleed),
                          r.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 14);
    });
    for (int sIx = 0; sIx < kStreams; ++sIx)
    {
        const int x = 28 + sIx * 213;
        xScreen ({ x, 450, 205, 28 }, [this, sIx] (juce::Graphics& g, juce::Rectangle<float> r)
        { const int m = mode(); const bool on = sIx < kStreamCount[m]; g.setColour (on ? tcon::kStream[sIx] : tcon::kTextDim.withAlpha (0.3f)); g.fillRect (r.getX() + 8.0f, r.getCentreY() - 3.0f, 6.0f, 6.0f); g.setColour (on ? tcon::kText : tcon::kTextDim.withAlpha (0.4f)); g.setFont (tcon::mono (9.5f)); g.drawText (on ? juce::String (sIx + 1) + " " + juce::String (kStreamNames[m][sIx]).toUpperCase() : juce::String ("--"), r.withTrimmedLeft (22.0f), juce::Justification::centredLeft, false); });
        cycleKey (pDest0 + sIx, { x, 484, 205, 40 });
    }
    xScreen ({ 28, 532, 844, 80 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    { g.setColour (tcon::kTextDim); g.setFont (tcon::mono (9.0f, false)); g.drawFittedText (typed.paramHelp (pDest0), r.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 4); });

    // =========================================================================
    // PAGE 3: GAME. Material, Intensity layers, the output meters
    building = 2;
    extraPanels.push_back ({ { 20, 64, 560, 276 }, 2 }); extraPanels.push_back ({ { 588, 64, 292, 276 }, 2 }); extraPanels.push_back ({ { 20, 348, 560, 276 }, 2 }); extraPanels.push_back ({ { 588, 348, 292, 276 }, 2 });
    extraCaps.push_back ({ "MATERIAL", { 34, 69, 200, 14 }, 2 }); extraCaps.push_back ({ "INTENSITY", { 602, 69, 200, 14 }, 2 }); extraCaps.push_back ({ "THE STREAMS", { 34, 353, 200, 14 }, 2 }); extraCaps.push_back ({ "OUTPUT", { 602, 353, 200, 14 }, 2 });
    xScreen ({ 28, 88, 372, 246 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawMaterial (g, r); });
    cycleKey (pMaterial, { 408, 90, 164, 26 });
    xDial (pMatAmount, "Amount", { 408, 124, 78, 66 }); xDial (pMatSize, "Size", { 490, 124, 78, 66 });
    xDial (pMatDamp, "Damping", { 408, 196, 78, 66 });
    xScreen ({ 490, 196, 82, 66 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::noteT<TStyle> (g, r, "Small is bright, large is deep. Damping dulls the ring.", 8.0f); });
    xScreen ({ 408, 268, 164, 66 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::noteT<TStyle> (g, r, "The material shapes each stream's spectrum. The Material dials below say how much each stream gets.", 8.0f); });
    xScreen ({ 596, 88, 276, 156 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawLayers (g, r); });
    xDial (pIntens, "Intensity", { 596, 250, 138, 84 }); xDial (pLayWidth, "Fade Width", { 738, 250, 134, 84 });
    xScreen ({ 28, 372, 544, 92 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawStack (g, r); });
    for (int sIx = 0; sIx < kStreams; ++sIx)
    {
        const int x = 28 + sIx * 138;
        xScreen ({ x, 470, 130, 16 }, [this, sIx] (juce::Graphics& g, juce::Rectangle<float> r) { const bool on = sIx < kStreamCount[mode()]; g.setColour (on ? tcon::kStream[sIx] : tcon::kTextDim.withAlpha (0.3f)); g.setFont (tcon::mono (9.0f)); g.drawText (on ? juce::String (kStreamNames[mode()][sIx]).toUpperCase() : "-", r, juce::Justification::centred, false); });
        xDial (pMatS0 + sIx, "Material", { x + 20, 488, 90, 62 });
        xDial (pLayStart0 + sIx, "Comes in", { x + 20, 552, 90, 62 });
    }
    xScreen ({ 596, 372, 276, 244 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::titleT<TStyle> (g, r, "EVERY SPEAKER"); sk::game::drawMetersT<TStyle> (g, r.withTrimmedTop (22.0f).reduced (6.0f, 4.0f), meters); });
    building = 1;

    // ---- the path strip and the spectrum graph sit above every page; the page content starts lower (applyShift)
    for (auto* ch : getChildren())
        if (ch != &brand && ch != &presetScreen && ch != &prevKey && ch != &nextKey && ch != &helpButton && ch != &licenceKey && ch != &skinKey && ch != &bypassKey && ch != &pageKey1 && ch != &pageKey2 && ch != &thirdKey)
        {
            int pg = 0; for (auto& e : pageOf) if (e.c == ch) pg = e.page;
            baseBounds.push_back ({ ch, ch->getBounds(), pg });
        }
    pathScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawPath (g, r); };
    sharedScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawSpectrum (g, r); if (darkSkin) sk::slate::cracks (g, r); };
    pathScreen.setBounds (28, 68, 844, 76); sharedScreen.setBounds (28, 156, 844, kGraph - 14);
    addAndMakeVisible (pathScreen); addAndMakeVisible (sharedScreen);
    {
        struct PathPick : juce::Component
        {
            std::function<void (juce::Point<float>)> onPick;
            PathPick() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
            void mouseDown (const juce::MouseEvent& e) override { if (onPick) onPick (e.position); }
        };
        auto* pk = new PathPick();
        pk->onPick = [this] (juce::Point<float> p)
        {
            const auto bl = pathBlocks(); const int i = sk::path::hit (pathScreen.getLocalBounds().toFloat(), (int) bl.size(), p);
            if (i >= 0) { const int pg = sk::path::targetPage (bl[(size_t) i], page); if (pg >= 0) setPage (pg); }
        };
        pk->setBounds (pathScreen.getBounds()); pathPick.reset (pk); addAndMakeVisible (*pathPick);
    }
    applyShift();
}

// the page content sits below the path strip, and below the shared graph on EXTRAS and GAME; on MAIN the graph screens grow by that room instead
void TemperConsole::applyShift()
{
    for (auto& e : baseBounds)
    {
        auto b = e.b;
        if (e.page == 0)
        {
            if (e.c == &mainScreen || e.c == &statusScreen || e.c == &hexScreen) b.setHeight (b.getHeight() + kGraph);
            else if (b.getY() >= 190) b = b.translated (0, kGraph);
            b = b.translated (0, kStrip);
        }
        else b = b.translated (0, kShift);
        e.c->setBounds (b);
    }
    sharedScreen.setVisible (page != 0);
}

// one line a block: name, two short values, on / off, the pages its controls are on (the table the path strip reads)
std::vector<sk::path::Block> TemperConsole::pathBlocks() const
{
    using namespace sk::path;
    using namespace tpr;
    auto P = [this] (int i) { return typed.getParam (i); };
    auto pct = [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; };
    auto ch = [this] (int p) { return juce::String (typed.info (p).choices[juce::jlimit (0, typed.info (p).numChoices - 1, juce::roundToInt (typed.getParam (p)))]).toUpperCase(); };
    const int md = mode(), nS = kStreamCount[md], q = juce::jlimit (0, 2, juce::roundToInt (P (pQuality)));
    juce::String t1, t2;
    switch (md)
    {
        case mTransient: t1 = "TILT " + juce::String (juce::roundToInt (P (pTrTilt))); t2 = "DECAY " + juce::String (juce::roundToInt (P (pTrDecay))); break;
        case mFreq:      t1 = "SPLITS " + juce::String (juce::roundToInt (P (pFqSplits))); t2 = "SPIN " + juce::String (juce::roundToInt (P (pFqSpin))); break;
        case mLoud:      t1 = "LOUD " + juce::String (juce::roundToInt (P (pLdLoud))); t2 = "QUIET " + juce::String (juce::roundToInt (P (pLdQuiet))); break;
        default:         t1 = "LOW " + juce::String (juce::roundToInt (P (pHaLow))); t2 = "HIGH " + juce::String (juce::roundToInt (P (pHaHigh))); break;
    }
    int muted = 0, solo = 0, outs = 0;
    for (int s = 0; s < nS; ++s)
    {
        if (P (streamParam (s, fMute)) > 0.5f) ++muted;
        if (P (streamParam (s, fSolo)) > 0.5f) ++solo;
        if (juce::roundToInt (P (pDest0 + s)) != 0) ++outs;
    }
    const bool mat = juce::roundToInt (P (pMaterial)) > 0 && P (pMatAmount) > 0.0f;
    const bool lay = P (pIntens) < 99.5f;
    return {
        { "IN", "", "", true, 0, true },
        { "SPLIT", juce::String (kModeNames[md]).toUpperCase(), juce::String (kQualityMs[q]) + "MS", true, pageMain },
        { "TUNE", t1, t2, true, pageMain },
        { "ANALYSIS", ch (pOverlap), "EDGE " + ch (pEdge), true, pageExtras },
        { "MASKS", "BLEED " + juce::String (juce::roundToInt (P (pBleed))), "SMTH " + pct (P (pBinSmooth)), P (pBleed) > 0.5f || P (pBinSmooth) > 0.5f, pageExtras },
        { "STREAMS", juce::String (nS) + " STREAMS", muted > 0 ? juce::String (muted) + " MUTED" : (solo > 0 ? juce::String (solo) + " SOLO" : juce::String()), true, pageMain },
        { "MATERIAL", mat ? ch (pMaterial) : juce::String ("OFF"), mat ? pct (P (pMatAmount)) : juce::String(), mat, pageGame },
        { "LAYERS", pct (P (pIntens)), "W " + pct (P (pLayWidth)), lay, pageGame },
        { "ROOM", ch (pMotion), "DIST " + pct (P (pDistance)), ! haveView || view.slots >= 6, pageExtras },
        { "OUTPUTS", outs > 0 ? juce::String (outs) + " PAIRS" : juce::String ("MAIN MIX"), "REAR " + pct (P (pRearLvl)), outs > 0, pageExtras },
        { "MIX", pct (P (pMix)), juce::String (P (pOutput), 1) + " DB", true, pageMain },
    };
}

void TemperConsole::drawPath (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace tcon;
    sk::path::Colours c;
    c.text = kText; c.dim = kTextDim; c.accent = darkSkin ? sk::slate::emberHi : kLit; c.here = kText;
    c.page[0] = juce::Colour (0xff9fe0b4); c.page[1] = juce::Colour (0xffffc46b); c.page[2] = juce::Colour (0xffff9bb8);
    sk::path::draw (g, r, pathBlocks(), page, inSm, c, mono (9.5f), mono (9.5f, true), mono (8.0f, false), mono (8.0f, true));
}

void TemperConsole::flip (const char* id)
{
    if (auto* prm = typed.state->getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->getValue() < 0.5f ? 1.0f : 0.0f);
        prm->endChangeGesture();
    }
}

void TemperConsole::presetMenu()
{
    juce::PopupMenu m;
    const int cur = typed.getPresetIndex();
    for (int i = 0; i < typed.numPresets(); ++i) m.addItem (i + 1, typed.presetName (i), true, i == cur);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetScreen).withMaximumNumColumns (3),
                     [this] (int r) { if (r > 0) typed.applyPreset (r - 1); });
}

void TemperConsole::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f))
        {
            juce::String err;
            msg = sound.load (juce::File (f), err) ? "KEPT " + juce::File (f).getFileNameWithoutExtension() : err;
            msgTicks = 60;
            return;
        }
}

void TemperConsole::setMode (int m)
{
    int shownCells = 0;
    for (auto& c : cells)
    {
        const bool on = c.mode == m;
        c.comp->setVisible (on && page == 0);
        if (on) ++shownCells;
    }
    modeNote.setVisible (shownCells <= 3);
    const int n = kStreamCount[m];
    for (int s = 0; s < kStreams; ++s)
    {
        auto& st = strips[(size_t) s];
        const bool on = s < n;
        for (juce::Component* c : { (juce::Component*) &st.meter, (juce::Component*) st.gain.get(), (juce::Component*) st.pan.get(), (juce::Component*) &st.mute, (juce::Component*) &st.solo })
            c->setVisible (on);
    }
    repaint();
}

void TemperConsole::timerCallback()
{
    if (typed.copyView (view)) haveView = true;
    blink = (blink + 1) % 30;
    if (tcon::darkSkin)                                                      // the haunting: the glow, the eye, the cracks (about 15 repaints a second)
    {
        sk::slate::haunt().tick (haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f, haveView && view.outLevel >= 0.98f);
        if ((++hauntTick & 1) == 0) repaint();
    }
    if (haveView)
    {
        const bool changed = sound.poll (view.memVersion);
        if (lastCaptures >= 0 && view.captures != lastCaptures) sound.captured();
        lastCaptures = view.captures;
        set.poll (changed, sound.hasSound());
        armKey.text = view.recording ? "RECORDING" : (view.armed ? "ARMED..." : "ARM INPUT");
    }
    if (msgTicks > 0) --msgTicks;

    const int m = mode();
    if (m != shownMode) { shownMode = m; setMode (m); }

    for (auto* k : { &prevKey, &nextKey, &bypassKey, &licenceKey, &armKey, &skinKey, &pageKey1, &pageKey2, &thirdKey }) k->refresh();
    for (auto& k : xKeys) k->refresh();
    for (auto& d : xDials) d->refresh();
    for (auto& x : xScreens) x->repaint();
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String tx = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != tx) { c.first->text = tx; c.first->repaint(); }
    }
    if (! startPageDone) { startPageDone = true; if (const char* e = std::getenv ("SK_START_PAGE")) setPage (std::atoi (e)); if (std::getenv ("SK_DARK") != nullptr) skinKey.onClick(); }     // for the screenshot tool
    for (auto& k : modeKeys) k->refresh();
    exportSeg->refresh(); qualitySeg->refresh();
    mixDial->refresh(); outDial->refresh();
    for (auto& c : cells) if (c.refresh) c.refresh();
    { float m8[8]; const int mk = typed.copyMeters (m8); meters.update (m8, mk); }
    inSm += ((haveView ? view.inLevel : 0.0f) - inSm) * 0.35f;
    for (auto& st : strips) { st.gain->refresh(); st.pan->refresh(); st.mute.refresh(); st.solo.refresh(); }
    for (tcon::Screen* s : { &presetScreen, &pathScreen, &sharedScreen, &mainScreen, &statusScreen, &hexScreen, &exportScreen }) s->repaint();
    for (auto& st : strips) { st.name.repaint(); st.meter.repaint(); }
    if (licenceKey.isVisible() && typed.licensed.load()) licenceKey.setVisible (false);
}

//==============================================================================
void TemperConsole::paint (juce::Graphics& g)
{
    using namespace tcon;
    const auto b = getLocalBounds().toFloat();
    auto panels = [this] (juce::Graphics& gg)
    {
        cream (gg, { 20, 14, 860, 40 });
        cream (gg, { 20, 62, 860, 82 });                                                  // the path strip (every page)
        const float S = (float) kStrip, E = (float) kGraph;
        if (page >= 1)
        {
            cream (gg, { 20, 150, 860, (float) kGraph });                                 // the shared graph
            for (const auto& e : extraPanels) if (e.pg == page) cream (gg, e.r.translated (0.0f, (float) kShift));
            return;
        }
        // MAIN: the graph screens grow by the room the shared graph takes; what sits below them moves down
        cream (gg, { 20, 64 + S, 262, 118 + E });
        cream (gg, { 20, 190 + S + E, 262, 162 });
        cream (gg, { 290, 64 + S, 430, 232 + E });
        cream (gg, { 290, 304 + S + E, 430, 48 });
        cream (gg, { 728, 64 + S, 152, 140 + E });
        well (gg, { 728, 212 + S + E, 152, 140 });
        cream (gg, { 20, 362 + S + E, 424, 230 });
        cream (gg, { 452, 362 + S + E, 428, 230 });
    };
    if (darkSkin)
    {
        sk::slate::backdrop (g, b);                                   // the glow behind is live (it breathes); the panels and their nails are drawn once and kept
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
    if (page >= 1) { for (const auto& c : extraCaps) if (c.pg == page) caption (g, c.t, c.r.translated (0.0f, (float) kShift), kInk); }
    else {
    const float dy = (float) (kStrip + kGraph);
    caption (g, "BLEND", { 740, 215 + dy, 100, 12 }, kInk);
    caption (g, "QUALITY", { 740, 300 + dy, 100, 12 }, kInk);
    caption (g, "THE SPLIT", { 34, 367 + dy, 160, 14 }, kInk);
    caption (g, "THE STREAMS", { 466, 367 + dy, 160, 14 }, kInk);
    caption (g, "DELAY " + juce::String (kQualityMs[juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pQuality)))]) + " MS", { 290, 367 + dy, 138, 14 }, kInkDim, juce::Justification::centredRight);
    }
    grimoire::credit (g, juce::Rectangle<float> (20.0f, (float) kH - 28.0f, (float) kW - 40.0f, 18.0f), col (0xff8a8272), juce::Justification::centred);
}

//==============================================================================
void TemperConsole::drawSpectrum (juce::Graphics& g, juce::Rectangle<float> scr)
{
    using namespace tcon;
    const int md = mode(), nS = kStreamCount[md];
    const auto head = scr.withHeight (26.0f).reduced (12.0f, 0.0f);
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> " + juce::String (kModeNames[md]).toUpperCase() + " SPLIT", head, juce::Justification::centredLeft, false);
    if (darkSkin) sk::slate::flickerRune (g, mono (11.0f), ">> " + juce::String (kModeNames[md]).toUpperCase() + " SPLIT", head, kScreen);
    {
        float x = head.getRight();
        for (int s = nS - 1; s >= 0; --s)
        {
            const juce::String nm = juce::String (kStreamNames[md][s]).toUpperCase();
            const float w = (float) nm.length() * 6.6f + 12.0f;
            x -= w + 8.0f;
            g.setColour (kStream[s]); g.fillRect (x, head.getCentreY() - 3.0f, 6.0f, 6.0f);
            g.setColour (kTextDim); g.setFont (mono (9.5f)); g.drawText (nm, juce::Rectangle<float> (x + 9.0f, head.getY(), w, head.getHeight()), juce::Justification::centredLeft, false);
        }
    }
    const auto in = scr.reduced (12.0f, 8.0f).withTrimmedTop (22.0f);
    g.setColour (kTextDim.withAlpha (0.25f));
    for (int i = 0; i <= 4; ++i) g.fillRect (in.getX(), in.getY() + in.getHeight() * (float) i / 4.0f, in.getWidth(), 1.0f);
    const float bw = in.getWidth() / (float) Dsp::kDisp;
    for (int b = 0; b < Dsp::kDisp; ++b)
    {
        float lvl = 0.0f, cr = 0.0f, cg = 0.0f, cb = 0.0f, tot = 0.0f;
        if (haveView)
        {
            lvl = view.level[(size_t) b];
            for (int s = 0; s < nS; ++s)
            {
                const float w = view.share[(size_t) s][(size_t) b];
                cr += w * kStream[s].getFloatRed(); cg += w * kStream[s].getFloatGreen(); cb += w * kStream[s].getFloatBlue(); tot += w;
            }
        }
        const juce::Colour c = tot > 0.01f ? juce::Colour::fromFloatRGBA (cr / tot, cg / tot, cb / tot, 1.0f) : kTextDim.withAlpha (0.5f);
        const float h = juce::jmax (2.0f, in.getHeight() * lvl);
        g.setColour (c.withAlpha (0.92f));
        g.fillRect (in.getX() + (float) b * bw + 1.0f, in.getBottom() - h, bw - 2.0f, h);
    }
    // what the mode is cutting on
    auto yOf = [&] (float db) { return in.getBottom() - in.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 90.0f) / 80.0f); };
    auto xOfHz = [&] (float hz) { return in.getX() + in.getWidth() * juce::jlimit (0.0f, 1.0f, std::log (hz / 40.0f) / std::log (16000.0f / 40.0f)); };
    g.setColour (kText.withAlpha (0.6f));
    if (md == mLoud)
    {
        g.drawHorizontalLine ((int) yOf (typed.getParam (pLdLoud) - 18.0f), in.getX(), in.getRight());
        g.drawHorizontalLine ((int) yOf (typed.getParam (pLdQuiet) - 18.0f), in.getX(), in.getRight());
    }
    else if (md == mHarmonic)
    {
        g.drawVerticalLine ((int) xOfHz (typed.getParam (pHaLow)), in.getY(), in.getBottom());
        g.drawVerticalLine ((int) xOfHz (typed.getParam (pHaHigh)), in.getY(), in.getBottom());
        if (haveView && view.f0 > 20.0f)
            for (int h = 1; h < 40 && view.f0 * (float) h < 16000.0f; ++h)
            {
                g.setColour ((h % 2 == 1 ? kStream[0] : kStream[1]).withAlpha (0.85f));
                g.fillRect (xOfHz (view.f0 * (float) h) - 1.0f, in.getY(), 2.0f, 6.0f);
            }
    }
    if (dropping)
    {
        g.setColour (kLit.withAlpha (0.18f)); g.fillRect (scr);
        g.setColour (kLit); g.setFont (mono (14.0f)); g.drawText ("DROP A SOUND", scr, juce::Justification::centred, false);
    }
}

void TemperConsole::drawStatus (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace tcon;
    const int md = mode(), q = juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pQuality)));
    juce::String snd = msgTicks > 0 && msg.isNotEmpty() ? msg.toUpperCase()
                     : sound.hasSound() ? (sound.soundName() + " " + juce::String (sound.seconds(), 1) + " S").toUpperCase() : juce::String ("NONE KEPT");
    const juce::String lines[] = { "TEMPER / SPLIT", ">> IN PROGRESS...", "", ">> MODE    " + juce::String (kModeNames[md]).toUpperCase(),
                                   ">> STREAMS " + juce::String (kStreamCount[md]) + "   DELAY " + juce::String (kQualityMs[q]) + " MS", ">> SOUND   " + snd };
    float y = r.getY() + 9.0f;
    for (int i = 0; i < 6; ++i)
    {
        g.setColour (i == 0 ? kText : (i == 1 ? kTextDim : kText));
        g.setFont (mono (i == 0 ? 11.5f : 10.0f));
        g.drawText (lines[i], juce::Rectangle<float> (r.getX() + 12.0f, y, r.getWidth() - 20.0f, 14.0f), juce::Justification::centredLeft, true);
        y += i == 2 ? 6.0f : 14.0f;
    }
    float cx = r.getX() + 12.0f;
    if (darkSkin)                                                      // now and then the prompt types a line nobody sent
    {
        const juce::String w = sk::slate::corrupt (sk::slate::haunt().prompt(), 7);
        if (w.isNotEmpty())
        {
            const juce::String t = ">> " + w; g.setColour (kText); g.setFont (mono (10.0f));
            g.drawText (t, juce::Rectangle<float> (cx, y, r.getWidth() - 20.0f, 14.0f), juce::Justification::centredLeft, true);
            cx += g.getCurrentFont().getStringWidthFloat (t) + 3.0f;
        }
    }
    if (blink < 18) { g.setColour (kText); g.fillRect (cx, y + 2.0f, 6.0f, 9.0f); }
    // the streams: a level bar, the gain, and M / S when muted or soloed (the screen is tall: this is what it is for)
    y += 22.0f;
    g.setColour (kTextDim); g.setFont (mono (9.0f));
    g.drawText (">> STREAMS NOW", juce::Rectangle<float> (r.getX() + 12.0f, y, r.getWidth() - 20.0f, 12.0f), juce::Justification::centredLeft, false);
    y += 15.0f;
    for (int s = 0; s < kStreamCount[md]; ++s)
    {
        const float lv = haveView ? juce::jlimit (0.0f, 1.0f, view.stream[(size_t) s]) : 0.0f;
        const bool mute = typed.getParam (streamParam (s, fMute)) > 0.5f, solo = typed.getParam (streamParam (s, fSolo)) > 0.5f;
        const float gain = typed.getParam (streamParam (s, fGain));
        const float x0 = r.getX() + 12.0f;
        g.setColour (kStream[s].withAlpha (mute ? 0.35f : 1.0f)); g.fillRect (x0, y + 4.0f, 6.0f, 6.0f);
        g.setColour (mute ? kTextDim : kText); g.setFont (mono (8.5f));
        g.drawText (juce::String (kStreamNames[md][s]).toUpperCase(), juce::Rectangle<float> (x0 + 10.0f, y, 66.0f, 14.0f), juce::Justification::centredLeft, true);
        const juce::Rectangle<float> bar (x0 + 80.0f, y + 3.0f, r.getWidth() - 12.0f - 80.0f - 92.0f, 8.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRect (bar);
        g.setColour (kStream[s].withAlpha (mute ? 0.3f : 0.9f)); g.fillRect (bar.withWidth (bar.getWidth() * lv));
        g.setColour (kTextDim); g.setFont (mono (8.5f));
        g.drawText ((gain > 0.05f ? "+" : "") + juce::String (gain, 1) + (mute ? " M" : solo ? " S" : ""), juce::Rectangle<float> (bar.getRight() + 4.0f, y, 88.0f, 14.0f), juce::Justification::centredLeft, false);
        y += 18.0f;
    }
    y += 4.0f;
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText (">> BLEND " + juce::String (juce::roundToInt (typed.getParam (pMix))) + "%   OUT " + juce::String (typed.getParam (pOutput), 1) + " DB",
                juce::Rectangle<float> (r.getX() + 12.0f, y, r.getWidth() - 20.0f, 13.0f), juce::Justification::centredLeft, true);
    y += 17.0f;
    static const char* const what[kNumModes] = {
        "Transient: hits go to one stream, the ring after them to another. Tilt and Decay set where the line falls.",
        "Freq: the spectrum is cut at the split points into up to four bands, each its own stream.",
        "Loud: the loud, middle and quiet parts of the spectrum, bin by bin, each get a stream.",
        "Harmonic: the notes' odd and even harmonics (or the fundamental) are pulled apart from the rest." };
    g.setColour (kTextDim.withAlpha (0.85f)); g.setFont (mono (8.0f, false));
    g.drawFittedText (what[md], juce::Rectangle<float> (r.getX() + 12.0f, y, r.getWidth() - 22.0f, juce::jmax (12.0f, r.getBottom() - y - 6.0f)).toNearestInt(), juce::Justification::topLeft, 5);
}

void TemperConsole::drawHex (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace tcon;
    const int md = mode();
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> MODE", r.withTrimmedLeft (10.0f).withHeight (20.0f), juce::Justification::centredLeft, false);
    const auto c = juce::Point<float> (r.getCentreX(), r.getCentreY() + 2.0f);
    const float R = 38.0f * juce::jlimit (1.0f, 1.7f, r.getHeight() / 124.0f);
    juce::Path hex;
    for (int i = 0; i < 6; ++i)
    {
        const float a = juce::degreesToRadians (30.0f + 60.0f * (float) i);
        const juce::Point<float> p (c.x + std::cos (a) * R * 0.92f, c.y + std::sin (a) * R);
        if (i == 0) hex.startNewSubPath (p); else hex.lineTo (p);
    }
    hex.closeSubPath();
    g.setColour (kText); g.strokePath (hex, juce::PathStrokeType (2.2f, juce::PathStrokeType::mitered));
    g.setFont (mono (24.0f)); g.drawText (juce::String (md + 1).paddedLeft ('0', 2), juce::Rectangle<float> (c.x - 30.0f, c.y - 16.0f, 60.0f, 32.0f), juce::Justification::centred, false);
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
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (juce::String (kModeNames[md]).toUpperCase(), r.withTrimmedTop (r.getHeight() - 20.0f), juce::Justification::centred, false);
}

void TemperConsole::drawExportScreen (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace tcon;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> EXPORT", r.withTrimmedLeft (10.0f).withHeight (16.0f), juce::Justification::centredLeft, false);
    juce::String t;
    if (haveView && view.recording) t = "RECORDING...";
    else if (haveView && view.armed) t = "ARMED. PLAY A SOUND ON THE TRACK.";
    else if (sound.hasSound()) t = (sound.soundName() + ", " + juce::String (sound.seconds(), 1) + " S\n" + (set.busy() ? "RENDERING STREAMS..." : "STREAMS READY: DRAG THEM OUT")).toUpperCase();
    else t = "ARM INPUT AND PLAY A SOUND, OR DROP A FILE ON THE SCREEN.";
    g.setColour (kText); g.setFont (mono (9.5f, false));
    g.drawFittedText (t, r.reduced (10.0f, 0.0f).withTrimmedTop (16.0f).toNearestInt(), juce::Justification::topLeft, 3, 1.0f);
}

void TemperConsole::drawMeter (juce::Graphics& g, juce::Rectangle<float> r, int s)
{
    using namespace tcon;
    const float lv = haveView ? juce::jlimit (0.0f, 1.0f, view.stream[(size_t) s]) : 0.0f;
    const int n = 14;
    const float h = (r.getHeight() - 8.0f) / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const bool on = (float) (i + 1) / (float) n <= lv + 0.001f;
        const juce::Rectangle<float> seg (r.getX() + 3.0f, r.getBottom() - 4.0f - (float) (i + 1) * h + 1.0f, r.getWidth() - 6.0f, h - 2.0f);
        g.setColour (on ? kStream[s] : kTextDim.withAlpha (0.22f));
        g.fillRoundedRectangle (seg, 1.5f);
    }
}



//==============================================================================
// page 3: Material, Intensity layers
void TemperConsole::drawMaterial (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace tcon; using namespace sk::game;
    titleT<TStyle> (g, r, "MATERIAL . WHAT IT DOES TO EACH STREAM");
    const auto a = r.reduced (14.0f, 30.0f).withTrimmedBottom (14.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    gridT<TStyle> (g, a, 8, 4);
    const int nb = tpr::Dsp::kDisp, nS = kStreamCount[mode()];
    const float t = now(), dbMax = 14.0f, dbMin = -30.0f;
    auto yOf = [&] (float db) { return a.getBottom() - a.getHeight() * (juce::jlimit (dbMin, dbMax, db) - dbMin) / (dbMax - dbMin); };
    g.setColour (kTextDim.withAlpha (0.5f)); g.drawHorizontalLine ((int) yOf (0.0f), a.getX(), a.getRight());
    const bool on = juce::roundToInt (typed.getParam (pMaterial)) > 0 && typed.getParam (pMatAmount) > 0.0f;
    if (! on || ! haveView) { g.setColour (kTextDim); g.setFont (mono (9.5f)); g.drawText ("CHOOSE A MATERIAL AND TURN AMOUNT UP", a, juce::Justification::centred, false); return; }
    for (int s = 0; s < nS; ++s)
    {
        juce::Path p;
        for (int b = 0; b < nb; ++b) { const float x = a.getX() + a.getWidth() * ((float) b + 0.5f) / (float) nb, y = yOf (view.matDb[(size_t) s][(size_t) b]); if (b == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); }
        g.setColour (kStream[s].withAlpha (0.9f)); g.strokePath (p, juce::PathStrokeType (1.6f));
        // a ring pulses at each peak
        for (int b = 1; b + 1 < nb; ++b)
        {
            const float v = view.matDb[(size_t) s][(size_t) b];
            if (v > 3.0f && v >= view.matDb[(size_t) s][(size_t) b - 1] && v >= view.matDb[(size_t) s][(size_t) b + 1])
            {
                const float x = a.getX() + a.getWidth() * ((float) b + 0.5f) / (float) nb, y = yOf (v), ph = std::fmod (t * 0.8f + 0.37f * (float) b, 1.0f);
                g.setColour (kStream[s].withAlpha (0.7f * (1.0f - ph))); g.drawEllipse (x - 3.0f - 9.0f * ph, y - 3.0f - 9.0f * ph, 6.0f + 18.0f * ph, 6.0f + 18.0f * ph, 1.2f);
            }
        }
    }
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText ("40 HZ", a.withTrimmedTop (a.getHeight() + 1.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
    g.drawText ("16 KHZ", a.withTrimmedTop (a.getHeight() + 1.0f).withHeight (11.0f), juce::Justification::centredRight, false);
    g.drawText ("+14 DB", a.withHeight (11.0f).translated (3.0f, 1.0f), juce::Justification::topLeft, false);
}

void TemperConsole::drawLayers (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace tcon; using namespace sk::game;
    titleT<TStyle> (g, r, "INTENSITY . WHEN EACH STREAM COMES IN");
    const auto a = r.reduced (14.0f, 30.0f).withTrimmedBottom (14.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    gridT<TStyle> (g, a, 4, 4);
    const float w = juce::jmax (0.01f, typed.getParam (pLayWidth) * 0.01f), in = typed.getParam (pIntens) * 0.01f, t = now();
    const int nS = kStreamCount[mode()];
    for (int s = 0; s < nS; ++s)
    {
        const float st = typed.getParam (pLayStart0 + s) * 0.01f;
        auto f = [&] (float x) { const float u = juce::jlimit (0.0f, 1.0f, (x - (st - w)) / w); return st <= 0.0f ? 1.0f : u * u * (3.0f - 2.0f * u); };
        curveT<TStyle> (g, a.reduced (0.0f, 4.0f), f, kStream[s], 1.8f);
        const float yv = f (in);
        g.setColour (kStream[s]); g.fillEllipse (a.getX() + a.getWidth() * in - 3.0f, a.getBottom() - 4.0f - (a.getHeight() - 8.0f) * yv - 3.0f, 6.0f, 6.0f);
    }
    g.setColour (kText.withAlpha (0.5f + 0.25f * std::sin (t * 5.0f))); g.fillRect (a.getX() + a.getWidth() * in - 0.5f, a.getY(), 1.0f, a.getHeight());
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText ("0", a.withTrimmedTop (a.getHeight() + 1.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
    g.drawText ("INTENSITY 100", a.withTrimmedTop (a.getHeight() + 1.0f).withHeight (11.0f), juce::Justification::centredRight, false);
}

void TemperConsole::drawStack (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace tcon; using namespace sk::game;
    titleT<TStyle> (g, r, "THE LAYERS NOW");
    const int nS = kStreamCount[mode()]; const float t = now();
    const auto a = r.reduced (14.0f, 26.0f).withTrimmedBottom (4.0f);
    const float rh = a.getHeight() / 4.0f;
    for (int s = 0; s < 4; ++s)
    {
        const auto row = juce::Rectangle<float> (a.getX(), a.getY() + rh * (float) s + 2.0f, a.getWidth(), rh - 5.0f);
        g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (row, 3.0f);
        if (s >= nS) { g.setColour (kTextDim.withAlpha (0.3f)); g.setFont (mono (8.5f)); g.drawText ("-", row, juce::Justification::centred, false); continue; }
        const float lv = haveView ? view.layer[(size_t) s] : 1.0f;
        const auto fill = row.withWidth (row.getWidth() * lv);
        g.setColour (kStream[s].withAlpha (0.35f)); g.fillRoundedRectangle (fill, 3.0f);
        const float sx = std::fmod (t * 60.0f + 40.0f * (float) s, juce::jmax (1.0f, fill.getWidth()));
        g.setColour (kStream[s].withAlpha (0.8f)); g.fillRect (fill.getX() + sx, fill.getY() + 2.0f, 3.0f, fill.getHeight() - 4.0f);
        g.setColour (kText); g.setFont (mono (8.5f));
        g.drawText (juce::String (kStreamNames[mode()][s]).toUpperCase() + "  " + juce::String (juce::roundToInt (lv * 100.0f)) + "%", row.reduced (6.0f, 0.0f), juce::Justification::centredLeft, false);
    }
}

//==============================================================================
// page 2: the machinery
void TemperConsole::setPage (int p)
{
    page = p; panelCache = {};
    for (auto& e : pageOf) e.c->setVisible (e.page == page);
    if (page == 0) setMode (mode());
    applyShift();
    repaint();
}

tcon::Key* TemperConsole::xKey (const juce::String& text, juce::Rectangle<int> b, float font, std::function<bool()> on, std::function<void()> click, const juce::String& tip)
{
    auto k = std::make_unique<tcon::Key> (text);
    k->font = font; k->isOn = std::move (on); k->onClick = std::move (click); k->setTooltip (tip); k->setBounds (b);
    addAndMakeVisible (*k); reg (*k); xKeys.push_back (std::move (k)); return xKeys.back().get();
}

tcon::Key* TemperConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = xKey ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); return k;
}

tcon::Dial* TemperConsole::xDial (int param, const juce::String& label, juce::Rectangle<int> b)
{
    auto d = std::make_unique<tcon::Dial> (typed, param, label);
    d->setBounds (b); addAndMakeVisible (*d); reg (*d); xDials.push_back (std::move (d)); return xDials.back().get();
}

tcon::Screen* TemperConsole::xScreen (juce::Rectangle<int> b, std::function<void (juce::Graphics&, juce::Rectangle<float>)> draw)
{
    auto s = std::make_unique<tcon::Screen>(); s->draw = std::move (draw); s->setBounds (b); addAndMakeVisible (*s); reg (*s);
    xScreens.push_back (std::move (s)); return xScreens.back().get();
}

void TemperConsole::drawRoom (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace tcon;
    const auto lit = darkSkin ? sk::slate::emberHi : kLit;
    const int slots = haveView ? view.slots : 2;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> " + juce::String (slots >= 8 ? "7.1" : (slots >= 6 ? "5.1" : (slots == 1 ? "MONO" : "STEREO"))) + " ROOM . " + juce::String (kMotionNames[juce::jlimit (0, 1, juce::roundToInt (typed.getParam (pMotion)))]).toUpperCase(), r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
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
    const float dist = typed.getParam (pDistance) * 0.01f, ma = haveView ? view.motionAngle : 0.0f;
    const int nS = kStreamCount[mode()];
    for (int s = 0; s < nS; ++s)
    {
        const bool main = juce::roundToInt (typed.getParam (pDest0 + s)) == 0;
        const float ang = typed.getParam (pAngle0 + s) + ma + typed.getParam (streamParam (s, fPan)) * 0.9f;
        const auto p = main ? at (R * (0.3f + 0.6f * dist), ang) : at (R * 1.18f, 150.0f + 40.0f * (float) juce::roundToInt (typed.getParam (pDest0 + s)));
        const float lv = haveView ? juce::jlimit (0.0f, 1.0f, view.stream[(size_t) s]) : 0.3f;
        sk::slate::halo (g, p, 12.0f, kStream[s], 0.2f + 0.45f * lv);
        g.setColour (kStream[s]); g.fillEllipse (p.x - 5.5f, p.y - 5.5f, 11.0f, 11.0f);
        g.setColour (juce::Colour (0xff0c0d10)); g.setFont (mono (8.0f)); g.drawText (juce::String (s + 1), juce::Rectangle<float> (p.x - 6.0f, p.y - 5.0f, 12.0f, 10.0f), juce::Justification::centred, false);
    }
    g.setColour (kText); g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
}

void TemperConsole::drawMasks (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace tcon;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> THE SHARE OF EACH STREAM, 40 HZ TO 16 KHZ", r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    const auto a = r.reduced (14.0f, 24.0f).withTrimmedBottom (6.0f);
    const int nS = kStreamCount[mode()], nb = tpr::Dsp::kDisp;
    g.setColour (kTextDim.withAlpha (0.2f)); g.fillRect (a.getX(), a.getBottom() - 0.5f, a.getWidth(), 1.0f);
    if (! haveView) return;
    const float bw = a.getWidth() / (float) nb;
    for (int b = 0; b < nb; ++b)
    {
        float y = a.getBottom();
        const float lvl = juce::jlimit (0.0f, 1.0f, view.level[(size_t) b]);
        for (int s = 0; s < nS; ++s)
        {
            const float h = a.getHeight() * lvl * juce::jlimit (0.0f, 1.0f, view.share[(size_t) s][(size_t) b]);
            g.setColour (kStream[s].withAlpha (0.85f)); g.fillRect (a.getX() + bw * (float) b + 1.0f, y - h, std::max (1.0f, bw - 2.0f), h); y -= h;
        }
    }
}
