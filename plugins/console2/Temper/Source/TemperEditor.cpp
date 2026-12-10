#include "SkPlaceClip.h"
#include "TemperEditor.h"
#include <algorithm>
#include "SkPresetMenu.h"
#include "SkSkinPref.h"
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
    void Dial::mouseDown (const juce::MouseEvent& e) { if (e.mods.isPopupMenu()) { sk::rnd::toggleLock (proc, index); repaint(); return; } if (prm == nullptr) return; dragging = true; startNorm = norm(); prm->beginChangeGesture(); }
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
            if (! toggle) { k->lockedFn = [this] { return sk::rnd::isLocked (proc, index); }; k->onLock = [this] { sk::rnd::toggleLock (proc, index); }; }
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
    tcon::applySkin (sk::skinpref::pick ((bool) typed.state->state.getProperty ("darkSkin", false) ? 1 : 0) >= 1);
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

    if (typed.binauralOffered())                                          // the monitor key (SkMonitor.h): Binaural, Lo/Ro, Lt/Rt, Mono; saved with the session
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
    prevKey.setBounds (214, 20, 34, 28); presetScreen.setBounds (252, 19, 144, 30); nextKey.setBounds (400, 20, 32, 28); randKey.setBounds (436, 20, 30, 28);
    randKey.text = "RND"; randKey.font = 8.5f; randKey.isOn = [] { return false; };
    randKey.onClick = [this] { randomisePage(); };
    randKey.onRightClick = [this] { randMenu(); };
    randKey.setTooltip ("Randomise this page: every dial and choice key on it moves to a random value in a safe range. Right-click a dial or a key to lock it (a padlock shows). Output, Ceiling, Solo, Mute and the like are never moved. Right-click RND to undo the last random or unlock the page.");
    addAndMakeVisible (randKey);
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
    if (typed.binauralOffered()) { licenceKey.font = 9.0f; licenceKey.setBounds (646, 20, 64, 28); binKey.setBounds (714, 20, 46, 28); skinKey.setBounds (764, 20, 46, 28); bypassKey.setBounds (814, 20, 56, 28); }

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
        if (c != &brand && c != &presetScreen && c != &prevKey && c != &nextKey && c != &helpButton && c != &licenceKey && c != &skinKey && c != &binKey && c != &bypassKey && c != &pageKey1 && c != &pageKey2 && c != &thirdKey)
            pageOf.push_back ({ c, 0 });
    // EXTRAS and GAME are a drawer: the spectrum graph stays on top, the settings are below it. Drag a stream's dot in the room.
    auto topGraph = [this]
    {
        extraPanels.push_back ({ { 20, 64, 860, 126 }, building });
        xScreen ({ 28, 72, 844, 110 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawSpectrum (g, r); if (tcon::darkSkin) sk::slate::cracks (g, r); });
    };
    const auto note = [this] (juce::Rectangle<int> b, juce::String text, float font = 8.5f)
    {
        xScreen (b, [text, font] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (tcon::kTextDim); g.setFont (tcon::mono (font)); g.drawFittedText (text, r.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 12); });
    };

    building = 1;
    topGraph();
    extraPanels.push_back ({ { 20, 198, 500, 420 }, 1 }); extraPanels.push_back ({ { 528, 198, 352, 420 }, 1 });
    extraCaps = { { "WHERE THE STREAMS SIT", { 34, 203, 260, 14 } }, { "ANALYSIS", { 542, 203, 200, 14 } }, { "STREAM OUTPUTS", { 542, 385, 200, 14 } } };
    {
        auto* room = xScreen ({ 28, 220, 300, 390 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawRoom (g, r); });
        room->setInterceptsMouseClicks (true, false); room->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        auto inner = [room] { return room->getLocalBounds().toFloat().reduced (1.5f); };
        room->onDown = [this, inner] (juce::Point<float> p) { roomDown (p, inner()); };
        room->onDrag = [this, inner] (juce::Point<float> p) { roomDrag (p, inner()); };
        room->onUp = [this] { dragStream = -1; };
        room->onWheel = [this, inner] (juce::Point<float> p, float dy) { roomWheel (p, dy, inner()); };
    }
    cycleKey (pMotion, { 342, 222, 170, 28 });
    xDial (pMotionRate, "Rate", { 342, 258, 84, 70 }); xDial (pRearLvl, "Rear", { 428, 258, 84, 70 });
    xScreen ({ 342, 336, 170, 40 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { g.setColour (tcon::kTextDim); g.setFont (tcon::mono (8.0f)); g.drawFittedText (juce::String (haveView && view.slots >= 6 ? "Surround track." : "Stereo: a dot sets its Pan."), r.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 2); });
    note ({ 342, 380, 170, 230 }, "Drag a stream's dot to place it: round the room is its angle (on a stereo track it sets the stream's Pan, and Orbit swings it), out from the middle is Distance (the same for every stream, and nearer is louder). Turn the wheel on a dot for that stream's level. A stream sent to its own output pair sits on the outer ring. BIN plays a stereo track as a 7.1 room, so the angles can be heard.\n\nThe split is taken from the left and right of the track; the other channels pass through at Mix below 100.", 8.0f);
    cycleKey (pOverlap, { 536, 222, 164, 28 }); cycleKey (pEdge, { 708, 222, 164, 28 });
    xDial (pShareMs, "Share ms", { 538, 258, 108, 90 }); xDial (pBinSmooth, "Freq smooth", { 650, 258, 108, 90 }); xDial (pBleed, "Bleed", { 762, 258, 108, 90 });
    note ({ 536, 352, 336, 30 }, "Smoothing steadies the masks (no warble when streams are soloed); Edge shapes them; Bleed lets the streams share.", 8.0f);
    for (int sIx = 0; sIx < kStreams; ++sIx)
    {
        const int y = 404 + sIx * 52;
        xScreen ({ 536, y, 130, 36 }, [this, sIx] (juce::Graphics& g, juce::Rectangle<float> r)
        { const int m = mode(); const bool on = sIx < kStreamCount[m]; g.setColour (on ? tcon::kStream[sIx] : tcon::kTextDim.withAlpha (0.3f)); g.fillRect (r.getX() + 8.0f, r.getCentreY() - 3.0f, 6.0f, 6.0f); g.setColour (on ? tcon::kText : tcon::kTextDim.withAlpha (0.4f)); g.setFont (tcon::mono (9.5f)); g.drawText (on ? juce::String (sIx + 1) + " " + juce::String (kStreamNames[m][sIx]).toUpperCase() : juce::String ("--"), r.withTrimmedLeft (22.0f), juce::Justification::centredLeft, false); });
        cycleKey (pDest0 + sIx, { 672, y, 200, 36 });
    }

    // =========================================================================
    // PAGE 3: GAME. Material, Intensity layers, the output meters
    building = 2;
    gameBand (pIntens, "Intensity");                                            // the game dial, THE GAME SENDS, Distance (SkGameBand.h)
    extraPanels.push_back ({ { 20, 198, 560, 200 }, 2 }); extraPanels.push_back ({ { 588, 198, 292, 200 }, 2 }); extraPanels.push_back ({ { 20, 406, 560, 212 }, 2 }); extraPanels.push_back ({ { 588, 406, 292, 212 }, 2 });
    extraCaps.push_back ({ "MATERIAL", { 34, 203, 200, 14 }, 2 }); extraCaps.push_back ({ "INTENSITY", { 602, 203, 200, 14 }, 2 }); extraCaps.push_back ({ "THE STREAMS", { 34, 411, 200, 14 }, 2 }); extraCaps.push_back ({ "OUTPUT", { 602, 411, 200, 14 }, 2 });
    xScreen ({ 28, 220, 300, 170 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawMaterial (g, r); });
    cycleKey (pMaterial, { 336, 222, 236, 26 });
    xDial (pMatAmount, "Amount", { 336, 254, 78, 66 }); xDial (pMatSize, "Size", { 414, 254, 78, 66 }); xDial (pMatDamp, "Damping", { 492, 254, 78, 66 });
    xScreen ({ 336, 324, 236, 66 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::noteT<TStyle> (g, r, "Small is bright, large is deep; Damping dulls the ring. The Material dials below say how much each stream gets.", 8.0f); });
    xScreen ({ 596, 220, 276, 110 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawLayers (g, r); });
    xDial (pIntens, "Intensity", { 596, 332, 90, 62 }); xDial (pIntensFollow, "Follow", { 688, 332, 90, 62 }); xDial (pLayWidth, "Fade Width", { 780, 332, 92, 62 });
    xScreen ({ 28, 428, 544, 90 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawStack (g, r); });
    for (int sIx = 0; sIx < kStreams; ++sIx)
    {
        const int x = 28 + sIx * 138;
        xScreen ({ x, 520, 130, 14 }, [this, sIx] (juce::Graphics& g, juce::Rectangle<float> r) { const bool on = sIx < kStreamCount[mode()]; g.setColour (on ? tcon::kStream[sIx] : tcon::kTextDim.withAlpha (0.3f)); g.setFont (tcon::mono (9.0f)); g.drawText (on ? juce::String (kStreamNames[mode()][sIx]).toUpperCase() : "-", r, juce::Justification::centred, false); });
        xDial (pMatS0 + sIx, "Material", { x, 536, 64, 72 });
        xDial (pLayStart0 + sIx, "Comes in", { x + 66, 536, 64, 72 });
    }
    xScreen ({ 596, 430, 276, 180 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::titleT<TStyle> (g, r, "EVERY SPEAKER"); sk::game::drawMetersT<TStyle> (g, r.withTrimmedTop (22.0f).reduced (6.0f, 4.0f), meters); });
    building = 1;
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
    sk::fillPresetMenu (m, typed, cur);
    sk::clip::addItems (m, typed, typed.getName());                                   // PLACE: copy / paste between consoles (SkPlaceClip.h)
    m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetScreen).withMaximumNumColumns (3),
                     [this] (int r) { if (sk::clip::handle (r, typed, typed.getName())) return; if (r > 0) typed.applyPreset (r - 1); });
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
    if (haveView)                                                            // the streams graph: a short history of each stream's energy, and the peak caps
    {
        histPos = (histPos + 1) % kHist;
        for (int s = 0; s < tpr::kStreams; ++s) hist[(size_t) s][(size_t) histPos] = view.stream[(size_t) s];
        for (int b = 0; b < Dsp::kDisp; ++b) peakHold[(size_t) b] = juce::jmax (view.level[(size_t) b], peakHold[(size_t) b] - 0.012f);
    }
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

    for (auto* k : { &prevKey, &nextKey, &bypassKey, &licenceKey, &armKey, &skinKey, &binKey, &pageKey1, &pageKey2, &thirdKey }) k->refresh();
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
    { float m8[8]; const int mk = typed.copyMeters (m8); float w8[8]; typed.copyWetMeters (w8); meters.update (m8, mk, w8); }
    for (auto& st : strips) { st.gain->refresh(); st.pan->refresh(); st.mute.refresh(); st.solo.refresh(); }
    for (tcon::Screen* s : { &presetScreen, &mainScreen, &statusScreen, &hexScreen, &exportScreen }) s->repaint();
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
        if (page >= 1) { for (const auto& e : extraPanels) if (e.pg == page) cream (gg, e.r); return; }
        cream (gg, { 20, 64, 262, 118 });
        cream (gg, { 20, 190, 262, 162 });
        cream (gg, { 290, 64, 430, 232 });
        cream (gg, { 290, 304, 430, 48 });
        cream (gg, { 728, 64, 152, 140 });
        well (gg, { 728, 212, 152, 140 });
        cream (gg, { 20, 362, 424, 230 });
        cream (gg, { 452, 362, 428, 230 });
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
    if (page >= 1) { for (const auto& c : extraCaps) if (c.pg == page) caption (g, c.t, c.r, kInk); }
    else {
    caption (g, "BLEND", { 740, 215, 100, 12 }, kInk);
    caption (g, "QUALITY", { 740, 300, 100, 12 }, kInk);
    caption (g, "THE SPLIT", { 34, 367, 160, 14 }, kInk);
    caption (g, "THE STREAMS", { 466, 367, 160, 14 }, kInk);
    caption (g, "DELAY " + juce::String (kQualityMs[juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pQuality)))]) + " MS", { 290, 367, 138, 14 }, kInkDim, juce::Justification::centredRight);
    }
    grimoire::credit (g, juce::Rectangle<float> (20.0f, (float) kH - 28.0f, (float) kW - 40.0f, 18.0f), col (0xff8a8272), juce::Justification::centred);
}

//==============================================================================
void TemperConsole::drawSpectrum (juce::Graphics& g, juce::Rectangle<float> scr)
{
    // 2.17: the streams graph shows what is happening now. Left: the spectrum, each band's bar cut into the streams that own it (a stream that
    // is not heard, muted or not soloed or not yet in at this Intensity, is drawn as a ghost), with falling peak caps. Right: one row for each
    // stream with its energy over the last three seconds, a dot that pulses while its mask moves, and a tag that says whether you hear it.
    using namespace tcon;
    const int md = mode(), nS = kStreamCount[md];
    auto heardOf = [this] (int s) { return ! haveView || (view.audible[(size_t) s] > 0.0f && view.layer[(size_t) s] > 0.05f); };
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
            const bool heard = heardOf (s);
            if (heard) { g.setColour (kStream[s]); g.fillRect (x, head.getCentreY() - 3.0f, 6.0f, 6.0f); }
            else { g.setColour (kStream[s].withAlpha (0.55f)); g.drawRect (x, head.getCentreY() - 3.0f, 6.0f, 6.0f, 1.0f); }
            g.setColour (heard ? kText : kTextDim.withAlpha (0.55f)); g.setFont (mono (9.5f));
            const juce::Rectangle<float> tr (x + 9.0f, head.getY(), w, head.getHeight());
            g.drawText (nm, tr, juce::Justification::centredLeft, false);
            if (! heard) g.fillRect (tr.getX(), tr.getCentreY(), (float) nm.length() * 5.9f, 1.0f);
        }
    }
    auto body = scr.reduced (12.0f, 8.0f).withTrimmedTop (22.0f);
    const float histW = juce::jlimit (150.0f, 330.0f, body.getWidth() * 0.4f);
    auto hp = body.removeFromRight (histW); body.removeFromRight (10.0f);
    auto labels = body.removeFromBottom (10.0f);
    const auto in = body;

    // ---- the spectrum
    g.setColour (kTextDim.withAlpha (0.25f));
    for (int i = 0; i <= 4; ++i) g.fillRect (in.getX(), in.getY() + in.getHeight() * (float) i / 4.0f, in.getWidth(), 1.0f);
    auto xOfHz = [&] (float hz) { return in.getX() + in.getWidth() * juce::jlimit (0.0f, 1.0f, std::log (hz / 40.0f) / std::log (16000.0f / 40.0f)); };
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    for (float hz : { 100.0f, 1000.0f, 10000.0f })
    {
        const float x = xOfHz (hz);
        g.fillRect (x, in.getBottom(), 1.0f, 3.0f);
        g.drawText (hz >= 1000.0f ? juce::String ((int) (hz / 1000.0f)) + "k" : juce::String ((int) hz), juce::Rectangle<float> (x - 16.0f, labels.getY() + 1.0f, 32.0f, labels.getHeight()), juce::Justification::centred, false);
    }
    const float bw = in.getWidth() / (float) Dsp::kDisp;
    for (int b = 0; b < Dsp::kDisp; ++b)
    {
        const float lvl = haveView ? view.level[(size_t) b] : 0.0f;
        float tot = 0.0f;
        if (haveView) for (int s = 0; s < nS; ++s) tot += view.share[(size_t) s][(size_t) b];
        const float H = juce::jmax (2.0f, in.getHeight() * lvl), x = in.getX() + (float) b * bw + 1.0f;
        if (tot < 0.01f) { g.setColour (kTextDim.withAlpha (0.5f)); g.fillRect (x, in.getBottom() - H, bw - 2.0f, H); }
        else
        {
            float y = in.getBottom();
            for (int s = 0; s < nS; ++s)
            {
                const float hh = H * view.share[(size_t) s][(size_t) b] / tot;
                if (hh < 0.4f) continue;
                y -= hh;
                g.setColour (heardOf (s) ? kStream[s].withAlpha (0.95f) : kStream[s].withAlpha (0.28f));
                g.fillRect (x, y, bw - 2.0f, hh);
            }
        }
        if (haveView)
        {
            const float py = in.getBottom() - juce::jmax (2.0f, in.getHeight() * peakHold[(size_t) b]);
            g.setColour (kText.withAlpha (0.55f)); g.fillRect (x, py - 1.0f, bw - 2.0f, 1.5f);
        }
    }
    // what the mode is cutting on
    auto yOf = [&] (float db) { return in.getBottom() - in.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 90.0f) / 80.0f); };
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

    // ---- the streams, one row each
    g.setColour (kTextDim.withAlpha (0.3f)); g.fillRect (hp.getX() - 5.0f, hp.getY(), 1.0f, hp.getHeight() + 10.0f);
    const float rowH = hp.getHeight() / (float) juce::jmax (1, nS);
    for (int s = 0; s < nS; ++s)
    {
        const auto row = juce::Rectangle<float> (hp.getX(), hp.getY() + rowH * (float) s, hp.getWidth(), rowH).reduced (0.0f, 1.5f);
        const bool heard = heardOf (s);
        const bool solo = typed.getParam (streamParam (s, fSolo)) > 0.5f, muted = typed.getParam (streamParam (s, fMute)) > 0.5f || (haveView && view.audible[(size_t) s] <= 0.0f);
        const bool layered = haveView && view.layer[(size_t) s] <= 0.05f && ! muted;
        const juce::Colour sc = kStream[s];
        auto r2 = row;
        auto tagR = r2.removeFromRight (34.0f);
        auto dotR = r2.removeFromRight (12.0f);
        auto nameR = r2.removeFromLeft (46.0f);
        g.setColour (heard ? sc : sc.withAlpha (0.4f)); g.setFont (mono (8.5f));
        g.drawText (juce::String (kStreamNames[md][s]).toUpperCase(), nameR, juce::Justification::centredLeft, true);
        // the energy of the last three seconds (the newest at the right)
        const auto sp = r2.reduced (2.0f, 1.0f);
        g.setColour (kTextDim.withAlpha (0.12f)); g.fillRect (sp);
        juce::Path area, line;
        area.startNewSubPath (sp.getX(), sp.getBottom());
        for (int i = 0; i < kHist; ++i)
        {
            const float v = hist[(size_t) s][(size_t) ((histPos + 1 + i) % kHist)];
            const float x = sp.getX() + sp.getWidth() * (float) i / (float) (kHist - 1), y = sp.getBottom() - sp.getHeight() * juce::jlimit (0.0f, 1.0f, v);
            area.lineTo (x, y); if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
        }
        area.lineTo (sp.getRight(), sp.getBottom()); area.closeSubPath();
        g.setColour (sc.withAlpha (heard ? 0.32f : 0.1f)); g.fillPath (area);
        g.setColour (sc.withAlpha (heard ? 0.95f : 0.4f)); g.strokePath (line, juce::PathStrokeType (1.3f));
        // the live level as a bright bar at the right edge of the trace
        const float lv = haveView ? juce::jlimit (0.0f, 1.0f, view.stream[(size_t) s]) : 0.0f;
        g.setColour (sc.withAlpha (heard ? 1.0f : 0.45f)); g.fillRect (sp.getRight() - 3.0f, sp.getBottom() - sp.getHeight() * lv, 3.0f, sp.getHeight() * lv);
        // the mask: a dot that lights while the stream's share of the spectrum is changing
        const float act = haveView ? juce::jlimit (0.0f, 1.0f, view.maskAct[(size_t) s]) : 0.0f;
        const auto dc = dotR.getCentre();
        g.setColour (kTextDim.withAlpha (0.3f)); g.drawEllipse (dc.x - 4.0f, dc.y - 4.0f, 8.0f, 8.0f, 1.0f);
        g.setColour (sc.withAlpha (0.25f + 0.75f * act)); g.fillEllipse (dc.x - 1.5f - 2.5f * act, dc.y - 1.5f - 2.5f * act, 3.0f + 5.0f * act, 3.0f + 5.0f * act);
        // the tag
        g.setFont (mono (8.0f));
        g.setColour (heard ? kText : kTextDim.withAlpha (0.8f));
        g.drawText (solo ? "SOLO" : (muted ? "MUTE" : (layered ? "LAYER" : "HEARD")), tagR, juce::Justification::centredRight, false);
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
}

void TemperConsole::drawHex (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace tcon;
    const int md = mode();
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> MODE", r.withTrimmedLeft (10.0f).withHeight (20.0f), juce::Justification::centredLeft, false);
    const auto c = juce::Point<float> (r.getCentreX(), r.getCentreY() + 2.0f);
    const float R = 38.0f;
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
    cycles.push_back ({ k, param });
    k->lockedFn = [this, param] { return sk::rnd::isLocked (typed, param); };
    k->onLock = [this, param] { sk::rnd::toggleLock (typed, param); };
    return k;
}

// RND: the dials and choice keys on show (whatever page is up, popovers included when open)
std::vector<int> TemperConsole::pageControls()
{
    std::vector<int> out;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& p)
    {
        for (auto* ch : p.getChildren())
        {
            if (! ch->isVisible() || ! ch->isEnabled() || ch == &randKey) continue;
            if (auto* d = dynamic_cast<tcon::Dial*> (ch)) { out.push_back (d->currentIndex()); continue; }
            if (auto* k = dynamic_cast<tcon::Key*> (ch)) { for (auto& ck : cycles) if (ck.first == k) out.push_back (ck.second); continue; }
            if (auto* sg = dynamic_cast<tcon::Segment*> (ch)) { if (typed.info (sg->param()).kind == 2) out.push_back (sg->param()); continue; }
            walk (*ch);
        }
    };
    walk (*this);
    std::sort (out.begin(), out.end()); out.erase (std::unique (out.begin(), out.end()), out.end());
    return out;
}
void TemperConsole::randomisePage() { randSession.randomise (typed, pageControls()); repaint(); }
void TemperConsole::randMenu()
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

// where a stream's dot sits (degrees, 0 in front): a surround room (or BIN) uses the angle, a stereo track its Pan
static float dotAngle (const sk::SkProcessorBase& p, int s, float ma, bool stereo)
{
    const float pan = p.getParam (streamParam (s, fPan)) * 0.01f;
    if (stereo) return juce::radiansToDegrees (std::asin (juce::jlimit (-1.0f, 1.0f, pan))) + ma;
    return p.getParam (pAngle0 + s) + ma + pan * 90.0f;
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
        const float ang = dotAngle (typed, s, ma, slots <= 2);
        const auto p = main ? at (R * (0.3f + 0.6f * dist), ang) : at (R * 1.18f, 150.0f + 40.0f * (float) juce::roundToInt (typed.getParam (pDest0 + s)));
        const float lv = haveView ? juce::jlimit (0.0f, 1.0f, view.stream[(size_t) s]) : 0.3f;
        sk::slate::halo (g, p, 12.0f, kStream[s], 0.2f + 0.45f * lv);
        g.setColour (kStream[s]); g.fillEllipse (p.x - 5.5f, p.y - 5.5f, 11.0f, 11.0f);
        g.setColour (juce::Colour (0xff0c0d10)); g.setFont (mono (8.0f)); g.drawText (juce::String (s + 1), juce::Rectangle<float> (p.x - 6.0f, p.y - 5.0f, 12.0f, 10.0f), juce::Justification::centred, false);
    }
    g.setColour (kText); g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
}

// ---- dragging the streams' dots in the room (EXTRAS)
namespace
{
    struct Ring { juce::Point<float> c; float R; };
    Ring ringOf (juce::Rectangle<float> r) { return { { r.getCentreX(), r.getCentreY() + 8.0f }, std::min (r.getWidth() * 0.5f - 24.0f, r.getHeight() * 0.5f - 22.0f) }; }
}

void TemperConsole::roomDown (juce::Point<float> p, juce::Rectangle<float> r)
{
    const auto k = ringOf (r);
    const float dist = typed.getParam (pDistance) * 0.01f, ma = haveView ? view.motionAngle : 0.0f;
    float best = 18.0f; dragStream = -1;
    for (int s = 0; s < kStreamCount[mode()]; ++s)
    {
        if (juce::roundToInt (typed.getParam (pDest0 + s)) != 0) continue;               // a stream on its own output pair has no place in the room
        const float a = juce::degreesToRadians (dotAngle (typed, s, ma, ! haveView || view.slots <= 2)), rad = k.R * (0.3f + 0.6f * dist);
        const float dd = p.getDistanceFrom ({ k.c.x + std::sin (a) * rad, k.c.y - std::cos (a) * rad });
        if (dd < best) { best = dd; dragStream = s; }
    }
    if (dragStream >= 0) roomDrag (p, r);
}

void TemperConsole::roomDrag (juce::Point<float> p, juce::Rectangle<float> r)
{
    if (dragStream < 0) return;
    const auto k = ringOf (r);
    const float dx = p.x - k.c.x, dy = p.y - k.c.y, len = std::sqrt (dx * dx + dy * dy);
    if (len > 5.0f)
    {
        const float ma = haveView ? view.motionAngle : 0.0f;
        const bool stereo = ! haveView || view.slots <= 2;
        float a = juce::radiansToDegrees (std::atan2 (dx, -dy)) - ma;
        while (a > 180.0f) a -= 360.0f;
        while (a < -180.0f) a += 360.0f;
        if (stereo)
        {
            // a stereo track has no behind: the place folds to the front half and is the stream's Pan; the angle follows so BIN and a surround track agree
            const float az = a > 90.0f ? 180.0f - a : (a < -90.0f ? -180.0f - a : a);
            const auto& pi = typed.info (streamParam (dragStream, fPan));
            const float pan = juce::jlimit (pi.lo, pi.hi, (float) juce::roundToInt (std::sin (juce::degreesToRadians (az)) * 100.0f));
            typed.setParamFromUi (streamParam (dragStream, fPan), pan);
            a = az - pan * 0.9f;
        }
        else a -= typed.getParam (streamParam (dragStream, fPan)) * 0.9f;
        while (a > 180.0f) a -= 360.0f;
        while (a < -180.0f) a += 360.0f;
        const auto& ai = typed.info (pAngle0 + dragStream);
        typed.setParamFromUi (pAngle0 + dragStream, juce::jlimit (ai.lo, ai.hi, (float) juce::roundToInt (a)));
    }
    const auto& di = typed.info (pDistance);
    typed.setParamFromUi (pDistance, juce::jlimit (di.lo, di.hi, (float) juce::roundToInt (juce::jlimit (0.0f, 1.0f, (len / k.R - 0.3f) / 0.6f) * 100.0f)));
}

void TemperConsole::roomWheel (juce::Point<float> p, float dy, juce::Rectangle<float> r)
{
    roomDown (p, r);
    if (dragStream < 0) return;
    const int idx = streamParam (dragStream, fGain); const auto& gi = typed.info (idx);
    typed.setParamFromUi (idx, juce::jlimit (gi.lo, gi.hi, typed.getParam (idx) + dy * 6.0f));
    dragStream = -1;
}

// the game band: the game dial (top left), THE GAME SENDS with SYNC / SWEEP / sweep time, the shared Distance and its track link (y 64 to 190, as on every console)
sk::band::Look TemperConsole::bandLook() const
{
    sk::band::Look lk; lk.text = tcon::kText; lk.dim = tcon::kTextDim; lk.lit = tcon::darkSkin ? sk::slate::emberHi : tcon::kLit; lk.grid = tcon::kTextDim.withAlpha (0.22f);
    lk.font = [] (float hh, bool b) { return tcon::mono (hh, b); }; return lk;
}
void TemperConsole::gameBand (int param, const juce::String& name)
{
    extraPanels.push_back ({ juce::Rectangle<float> (20, 64, 128, 126), 2 }); extraCaps.push_back ({ "THE GAME DIAL", { 32, 68, 112, 14 }, 2 });
    xDial (param, name, { 26, 84, 116, 102 });
    extraPanels.push_back ({ juce::Rectangle<float> (156, 64, 588, 126), 2 });
    bandWatch = std::make_unique<sk::band::Watch> (typed, param); bandName = name;
    auto* sc = xScreen ({ 164, 72, 572, 110 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::band::draw (g, r, *bandWatch, typed, bandName, bandLook()); });
    xKey ("SYNC", { 304, 154, 52, 22 }, 9.5f, [this] { return bandWatch->isSynced(); }, [this] { bandWatch->setSynced (! bandWatch->isSynced()); repaint(); },
         "SYNC on: one round of SWEEP lasts bars of the host's tempo and follows the song while it plays. Off: seconds.");
    bandSlider = std::make_unique<sk::band::Slider> (*bandWatch, bandLook());
    bandSlider->setBounds (362, 156, 220, 18); addAndMakeVisible (*bandSlider); reg (*bandSlider);
    xKey ("SWEEP", { 588, 154, 62, 22 }, 9.5f, [this] { return bandWatch->isSweeping(); }, [this] { bandWatch->toggleSweep(); },
         "The game dial moves up and down by itself, one round in the time beside it: hear the whole range while you set the rest. Off puts the dial back.");
    bandTime = std::make_unique<sk::band::TimeSlider> (*bandWatch, bandLook());
    bandTime->setBounds (656, 154, 72, 22); addAndMakeVisible (*bandTime); reg (*bandTime);
    bandWatch->onTick = [this, sc] { if (sc->isShowing()) { sc->repaint(); bandSlider->repaint(); bandTime->repaint(); } };
    if (typed.gameDistanceParam() >= 0)
    {
        extraPanels.push_back ({ juce::Rectangle<float> (752, 64, 128, 126), 2 }); extraCaps.push_back ({ "DISTANCE", { 764, 68, 112, 14 }, 2 });
        xDial (typed.gameDistanceParam(), "Distance", { 758, 82, 116, 84 });
        xKey ("TRACK LINK", { 762, 168, 108, 16 }, 8.0f, [this] { auto* f = typed.distanceLink(); return f != nullptr && f->isOn(); },
             [this] { auto* f = typed.distanceLink(); if (f != nullptr) typed.setDistanceLink (! f->isOn()); }, sk::band::distanceTip());
    }
}
