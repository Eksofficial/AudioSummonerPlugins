#include "TemperEditor.h"
#include <algorithm>
#include <cmath>

using namespace tpr;

namespace
{
    // the four stream colours: ember, sage, bone, steel (the old anvil's palette)
    const juce::Colour kStreamCol[kStreams] = { juce::Colour (0xffe07a3a), juce::Colour (0xff77ad88), juce::Colour (0xffe6d09a), juce::Colour (0xff7fa6b8) };
    const juce::Colour kScreen (0xff0b0b09), kScreenLine (0xff4b4730);
    const juce::Colour kGold (0xffb9a56b), kEmber (0xffe07a3a), kHot (0xfff6c27a);

    void temperPalette()
    {
        // 2.0.1: the old anvil's look again: soot, bone and a sage green, gold on the card, embers for the sparks
        skc::grimoireAccent() = { juce::Colour (0xff77ad88), juce::Colour (0xfff0e3c4), juce::Colour (0xffa39a7c), juce::Colour (0xff0b0b09) };
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff0b0b09); P.panel = juce::Colour (0xff15160f); P.line = juce::Colour (0xff4b4730);
        P.ink = juce::Colour (0xfff0e3c4); P.dim = juce::Colour (0xffa39a7c); P.accent = juce::Colour (0xff77ad88); P.accent2 = juce::Colour (0xfff0e3c4); P.glow = juce::Colour (0xff8fd0a4);
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.1f); }
    using PV = std::function<float (int)>;

    // small pictures for the cards
    void artSplit (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const tpr::Dsp::View*)
    {
        const int n = kStreamCount[juce::jlimit (0, kNumModes - 1, juce::roundToInt (pv (pMode)))];
        const float x0 = r.getX() + 10.0f, w = r.getWidth() - 20.0f, h = r.getHeight() - 20.0f;
        for (int i = 0; i < 24; ++i)
        {
            const float hh = h * (0.3f + 0.6f * std::abs (std::sin ((float) i * 0.7f)));
            g.setColour (kStreamCol[i % n].withAlpha (0.85f));
            g.fillRect (x0 + w * (float) i / 24.0f, r.getBottom() - 10.0f - hh, w / 24.0f - 2.0f, hh);
        }
    }
    void artBlend (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const tpr::Dsp::View*)
    {
        const float mix = juce::jlimit (0.0f, 1.0f, pv (pMix) * 0.01f);
        const auto c = r.getCentre();
        g.setColour (kStreamCol[0].withAlpha (0.35f + 0.6f * (1.0f - mix))); g.drawEllipse (c.x - 30.0f, c.y - 16.0f, 36.0f, 36.0f, 2.0f);
        g.setColour (kStreamCol[1].withAlpha (0.35f + 0.6f * mix)); g.drawEllipse (c.x - 6.0f, c.y - 16.0f, 36.0f, 36.0f, 2.0f);
    }
    void artExport (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const tpr::Dsp::View*)
    {
        const int n = pv (pExport) > 0.5f ? 12 : kStreamCount[juce::jlimit (0, kNumModes - 1, juce::roundToInt (pv (pMode)))];
        const int shown = std::min (n, 6);
        for (int i = 0; i < shown; ++i)
        {
            const float x = r.getX() + 12.0f + (float) i * (r.getWidth() - 36.0f) / (float) std::max (1, shown);
            g.setColour (kStreamCol[i % 4].withAlpha (0.85f)); g.fillRoundedRectangle (x, r.getCentreY() - 12.0f, 14.0f, 24.0f, 2.0f);
        }
    }

    class Caption : public juce::Component
    {
    public:
        explicit Caption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override { g.setColour (skc::brass); g.setFont (captionFont()); g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false); }
    private:
        juce::String text;
    };
}

//==============================================================================
// THE SPLIT: the dials of the chosen mode (one set of rows for each mode, only the chosen mode's are shown)
class ModeRows : public juce::Component
{
public:
    explicit ModeRows (TemperProcessor& p)
    {
        auto add = [&] (int mode, int param, const char* label)
        {
            rows.push_back (std::make_unique<sk::ui::Row> (p, param, label)); modes.push_back (mode);
            rows.back()->setStacked (true);   // the label and the value on one line, the slider under them (unstacked, the track had no room)
            addChildComponent (*rows.back());
        };
        add (mTransient, pTrTilt, "Tilt"); add (mTransient, pTrDecay, "Decay"); add (mTransient, pTrSmooth, "Smoothing");
        add (mFreq, pFqSplits, "Splits"); add (mFreq, pFqNudge, "Nudge"); add (mFreq, pFqSpin, "Spin");
        add (mLoud, pLdLoud, "Loud level"); add (mLoud, pLdQuiet, "Quiet level"); add (mLoud, pLdRise, "Rise"); add (mLoud, pLdFall, "Fall"); add (mLoud, pLdTilt, "Tilt"); add (mLoud, pLdRel, "Relative");
        add (mHarmonic, pHaLow, "Low"); add (mHarmonic, pHaHigh, "High"); add (mHarmonic, pHaGroups, "Harmonics"); add (mHarmonic, pHaSens, "Sensitivity"); add (mHarmonic, pHaTilt, "Tilt"); add (mHarmonic, pHaThresh, "Threshold");
    }
    void update (int mode)
    {
        if (mode == shown) return;
        shown = mode;
        int y = 0;
        for (size_t i = 0; i < rows.size(); ++i)
        {
            const bool on = modes[i] == mode;
            rows[i]->setVisible (on);
            if (on) { rows[i]->setBounds (0, y, getWidth(), 27); y += 30; }
        }
    }
    void resized() override { shown = -1; update (lastMode); }
    void setMode (int m) { lastMode = m; update (m); }
private:
    std::vector<std::unique_ptr<sk::ui::Row>> rows;
    std::vector<int> modes;
    int shown = -1, lastMode = 0;
};

//==============================================================================
// THE STREAMS: for each stream, its name and meter, Gain and Pan, Mute and Solo
class StreamStrips : public juce::Component
{
public:
    StreamStrips (TemperProcessor& p, TemperMap& m) : proc (p), map (m)
    {
        for (int s = 0; s < kStreams; ++s)
        {
            gain[(size_t) s] = std::make_unique<sk::ui::Row> (p, streamParam (s, fGain), "Gain");
            pan[(size_t) s] = std::make_unique<sk::ui::Row> (p, streamParam (s, fPan), "Pan");
            gain[(size_t) s]->setStacked (true); pan[(size_t) s]->setStacked (true);
            mute[(size_t) s] = std::make_unique<sk::ui::TextButton> ("M");
            solo[(size_t) s] = std::make_unique<sk::ui::TextButton> ("S");
            mute[(size_t) s]->onClick = [this, s] { flip (streamParam (s, fMute)); };
            solo[(size_t) s]->onClick = [this, s] { flip (streamParam (s, fSolo)); };
            mute[(size_t) s]->setTooltip (p.paramHelp (streamParam (s, fMute))); solo[(size_t) s]->setTooltip (p.paramHelp (streamParam (s, fSolo)));
            for (juce::Component* c : { (juce::Component*) gain[(size_t) s].get(), (juce::Component*) pan[(size_t) s].get(), (juce::Component*) mute[(size_t) s].get(), (juce::Component*) solo[(size_t) s].get() })
                addAndMakeVisible (c);
        }
    }
    void resized() override
    {
        const int h = 56, w = getWidth();
        for (int s = 0; s < kStreams; ++s)
        {
            const int y = s * h;
            mute[(size_t) s]->setBounds (w - 62, y + 2, 28, 24);
            solo[(size_t) s]->setBounds (w - 30, y + 2, 28, 24);
            gain[(size_t) s]->setBounds (0, y + 24, w / 2 - 4, 30);
            pan[(size_t) s]->setBounds (w / 2 + 4, y + 24, w / 2 - 4, 30);
        }
    }
    void update (int mode)
    {
        const int n = kStreamCount[mode];
        for (int s = 0; s < kStreams; ++s)
        {
            const bool on = s < n;
            for (juce::Component* c : { (juce::Component*) gain[(size_t) s].get(), (juce::Component*) pan[(size_t) s].get(), (juce::Component*) mute[(size_t) s].get(), (juce::Component*) solo[(size_t) s].get() }) c->setVisible (on);
            mute[(size_t) s]->setToggleState (proc.getParam (streamParam (s, fMute)) > 0.5f, juce::dontSendNotification);
            solo[(size_t) s]->setToggleState (proc.getParam (streamParam (s, fSolo)) > 0.5f, juce::dontSendNotification);
        }
        if (mode != lastMode) { lastMode = mode; repaint(); }
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const int mode = juce::jlimit (0, kNumModes - 1, juce::roundToInt (proc.getParam (pMode)));
        const int n = kStreamCount[mode];
        for (int s = 0; s < n; ++s)
        {
            const int y = s * 56;
            g.setColour (kStreamCol[s]); g.fillRoundedRectangle (0.0f, (float) y + 6.0f, 6.0f, 16.0f, 2.0f);
            g.setFont (captionFont()); g.setColour (skc::text);
            g.drawText (juce::String (kStreamNames[mode][s]).toUpperCase(), 12, y + 2, getWidth() / 2 - 20, 24, juce::Justification::centredLeft, false);
            const float lv = map.hasView() ? map.currentView().stream[(size_t) s] : 0.0f;
            const juce::Rectangle<float> m ((float) getWidth() / 2.0f - 6.0f, (float) y + 10.0f, (float) getWidth() / 2.0f - 74.0f, 8.0f);
            g.setColour (skc::border); g.fillRoundedRectangle (m, 2.0f);
            g.setColour (kStreamCol[s]); g.fillRoundedRectangle (m.withWidth (m.getWidth() * lv), 2.0f);
        }
    }

private:
    void flip (int param)
    {
        if (auto* prm = proc.state->getParameter (proc.info (param).id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (proc.getParam (param) < 0.5f ? 1.0f : 0.0f);
            prm->endChangeGesture();
        }
    }
    TemperProcessor& proc;
    TemperMap& map;
    std::array<std::unique_ptr<sk::ui::Row>, kStreams> gain, pan;
    std::array<std::unique_ptr<sk::ui::TextButton>, kStreams> mute, solo;
    int lastMode = -1;
};

//==============================================================================
// THE EXPORT: ARM INPUT, the status of the kept sound, and the chip to drag the streams out
class ExportCard : public juce::Component
{
public:
    ExportCard (std::function<void()> arm, std::function<std::vector<juce::File>()> files, std::function<bool()> busy, std::function<void (const std::vector<juce::File>&)> kept)
        : armButton ("ARM INPUT")
    {
        armButton.onClick = std::move (arm);
        armButton.setTooltip ("Arm, then play a sound on the track (or drop a file on the screen): it is kept, and the chip below gives you its streams as separate files.");
        addAndMakeVisible (armButton);
        chip.readyText = "DRAG THE STREAMS";
        chip.busyText = "RENDERING...";
        chip.files = std::move (files); chip.busy = std::move (busy); chip.onDragged = std::move (kept);
        chip.setTooltip ("Drag the files into your DAW or game project: every stream of the mode you are in (or of all four modes, see Export) as its own mono file. Right-click to save a copy.");
        addAndMakeVisible (chip);
    }
    void resized() override { armButton.setBounds (0, 0, getWidth(), 28); chip.setBounds (0, 34, getWidth(), 30); }
    void setStatus (const juce::String& s, bool armed, const juce::String& button) { if (s != status) { status = s; repaint(); } armButton.setToggleState (armed, juce::dontSendNotification); if (armButton.getButtonText() != button) armButton.setButtonText (button); }
    void paint (juce::Graphics& g) override
    {
        g.setColour (skc::dim); g.setFont (skc::sans (10.5f));
        g.drawFittedText (status, 0, 70, getWidth(), 46, juce::Justification::topLeft, 3, 1.0f);
    }
private:
    sk::ui::TextButton armButton;
    sk::rite::DragSet chip;
    juce::String status;
};

//==============================================================================
juce::AudioProcessorEditor* TemperTraits::createEditor (sk::SkProcessorBase& p)
{
    temperPalette();
    return sk::ui::makeEditor<TemperEditor> (static_cast<TemperProcessor&> (p));
}

//==============================================================================
TemperMap::TemperMap (TemperProcessor& p) : MapBase (p), typed (p) {}

void TemperMap::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (int i = 0; i < kNumModes; ++i) if (tabRect (i).contains (e.getPosition())) h = i;
    if (h != hoverTab) { hoverTab = h; setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); repaint(); }
}

void TemperMap::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < kNumModes; ++i)
        if (tabRect (i).contains (e.getPosition())) { proc.setParamFromUi (pMode, (float) i); return; }
}

void TemperMap::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

void TemperMap::tick()
{
    if (typed.copyView (view)) haveView = true;
    const float lv = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f;
    levelSm += (lv - levelSm) * 0.3f;
    // a sharp rise in the level throws sparks off the anvil, and it glows with the level
    {
        const float rise = lv - prevLv;
        prevLv = lv;
        if (rise > 0.06f)
        {
            const int n = 6 + (int) (18.0f * juce::jmin (1.0f, rise * 3.0f));
            for (int i = 0; i < n; ++i)
            {
                auto& s = sparks[(size_t) nextSpark]; nextSpark = (nextSpark + 1) % (int) sparks.size();
                const float a = (sparkRnd() - 0.5f) * 2.6f, sp = 50.0f + 150.0f * sparkRnd() * (0.4f + juce::jmin (1.0f, rise * 3.0f));
                s.x = kFaceX + (sparkRnd() - 0.5f) * 14.0f; s.y = kFaceY - 2.0f;
                s.vx = std::sin (a) * sp; s.vy = -std::cos (a) * sp * 0.9f;
                s.max = s.life = 0.35f + 0.7f * sparkRnd();
            }
        }
        constexpr float dt = 1.0f / 30.0f;
        for (auto& s : sparks)
            if (s.life > 0.0f) { s.life -= dt; s.x += s.vx * dt; s.y += s.vy * dt; s.vy += 320.0f * dt; s.vx *= 0.99f; }
        heat += (juce::jmin (1.0f, lv * 1.6f) - heat) * 0.2f;
    }
    repaint();
}

void TemperMap::paint (juce::Graphics& g)
{
    beginClip (g);
    if (! card.isValid())
    {
        card = sk::card::makeCard (860, 212, skc::bg, kGold, 4107u);
        anvil = sk::card::stipple ((int) tpr::art::W, (int) tpr::art::H, tpr::art::makeDots());
    }
    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));
    const int mode = juce::jlimit (0, kNumModes - 1, juce::roundToInt (param (pMode)));
    const int nS = kStreamCount[mode];
    const auto text = skc::text, dim = skc::dim, pink = skc::brass;   // (pink is the accent, whatever the colour)

    // the tabs, like the console's menu line
    for (int i = 0; i < kNumModes; ++i)
    {
        const auto r = tabRect (i).toFloat();
        const bool on = i == mode;
        g.setColour (on ? pink : (hoverTab == i ? text : dim));
        g.setFont (skc::title (12.5f));
        g.drawText (juce::String (kModeNames[i]).toUpperCase(), r, juce::Justification::centredLeft, false);
        if (on) g.fillRect (r.getX(), r.getBottom() + 1.0f, 28.0f, 2.0f);
    }

    // the screen
    const auto scr = screenRect().toFloat();
    g.setColour (kScreen); g.fillRoundedRectangle (scr, 6.0f);
    g.setColour (kScreenLine); g.drawRoundedRectangle (scr, 6.0f, 1.2f);
    {
        const auto in = scr.reduced (10.0f, 8.0f);
        const float bw = in.getWidth() / (float) Dsp::kDisp;
        for (int b = 0; b < Dsp::kDisp; ++b)
        {
            float lvl = 0.0f; float cr = 0.0f, cg = 0.0f, cb = 0.0f, tot = 0.0f;
            if (haveView)
            {
                lvl = view.level[(size_t) b];
                for (int s = 0; s < nS; ++s) { const float w = view.share[(size_t) s][(size_t) b]; cr += w * kStreamCol[s].getFloatRed(); cg += w * kStreamCol[s].getFloatGreen(); cb += w * kStreamCol[s].getFloatBlue(); tot += w; }
            }
            const juce::Colour c = tot > 0.01f ? juce::Colour::fromFloatRGBA (cr / tot, cg / tot, cb / tot, 1.0f) : kScreenLine;
            const float h = in.getHeight() * lvl;
            g.setColour (c.withAlpha (0.9f));
            g.fillRect (in.getX() + (float) b * bw + 1.0f, in.getBottom() - h, bw - 2.0f, h);
        }
        // what the mode is cutting on
        auto yOf = [&] (float db) { return in.getBottom() - in.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 90.0f) / 80.0f); };
        auto xOfHz = [&] (float hz) { return in.getX() + in.getWidth() * juce::jlimit (0.0f, 1.0f, std::log (hz / 40.0f) / std::log (16000.0f / 40.0f)); };
        g.setColour (text.withAlpha (0.55f));
        if (mode == mLoud)
        {
            g.drawHorizontalLine ((int) yOf (param (pLdLoud) - 18.0f), in.getX(), in.getRight());
            g.drawHorizontalLine ((int) yOf (param (pLdQuiet) - 18.0f), in.getX(), in.getRight());
        }
        else if (mode == mHarmonic)
        {
            g.drawVerticalLine ((int) xOfHz (param (pHaLow)), in.getY(), in.getBottom());
            g.drawVerticalLine ((int) xOfHz (param (pHaHigh)), in.getY(), in.getBottom());
            if (haveView && view.f0 > 20.0f)
                for (int h = 1; h < 40 && view.f0 * (float) h < 16000.0f; ++h)
                {
                    g.setColour ((h % 2 == 1 ? kStreamCol[0] : kStreamCol[1]).withAlpha (0.8f));
                    g.fillRect (xOfHz (view.f0 * (float) h) - 1.0f, in.getY(), 2.0f, 6.0f);
                }
        }
    }

    // the anvil, with its sparks and its glow
    {
        const juce::Point<float> face (kFaceX, kFaceY);
        glow (g, { face.x, face.y + 30.0f }, 70.0f, skc::brass, 0.05f);
        if (heat > 0.01f) glow (g, face, 46.0f, kEmber, 0.08f + 0.45f * heat);
        g.drawImageTransformed (anvil, juce::AffineTransform::scale (kAnvilS * 0.5f).translated (kAnvilX, kAnvilY));
        if (heat > 0.01f) glow (g, { face.x, face.y - 2.0f }, 22.0f, kHot, 0.22f * heat);
        for (const auto& s : sparks)
        {
            if (s.life <= 0.0f) continue;
            const float u = s.life / s.max;
            g.setColour (kHot.interpolatedWith (kEmber, 1.0f - u).withAlpha (juce::jmin (1.0f, u * 1.6f)));
            g.drawLine (s.x, s.y, s.x - s.vx * 0.03f, s.y - s.vy * 0.03f, 1.3f);
        }
    }
    // the stream meters under the anvil
    for (int s = 0; s < nS; ++s)
    {
        const float x = 690.0f + (float) s * 40.0f;
        const juce::Rectangle<float> m (x, 132.0f, 24.0f, 54.0f);
        g.setColour (kScreenLine); g.fillRoundedRectangle (m, 2.0f);
        const float lv = haveView ? view.stream[(size_t) s] : 0.0f;
        g.setColour (kStreamCol[s]); g.fillRoundedRectangle (m.withTrimmedTop (m.getHeight() * (1.0f - lv)), 2.0f);
    }
    if (dropping) { g.setColour (pink.withAlpha (0.2f)); g.fillRect (getLocalBounds().toFloat().reduced (8.0f)); g.setColour (pink); g.drawRect (getLocalBounds().toFloat().reduced (8.0f), 2.0f); }
    endClip (g);
}

//==============================================================================
TemperEditor::TemperEditor (TemperProcessor& p)
    : Editor (p, { "Tem", "per", "takes a sound apart and lets you rebuild it",
                   "TEMPER", "SPECTRAL SPLITTER", { "SPLIT" }, sk::ui::Emblem::circles, 3, "BOOK III", 3, 5 }),
      typed (p), map (p), sound (p, Dsp::kMaxSeconds),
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
    setMap (map);
    setTightRows();
    map.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        msg = sound.load (f, err) ? "Kept: " + f.getFileNameWithoutExtension() : err;
        msgTicks = 30;
    };

    // ---- the cards
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto art = [this, pv] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, pv, which] (juce::Graphics& g, juce::Rectangle<float> box)
        {
            const tpr::Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
            if (which == 0) artSplit (g, box, pv, v); else if (which == 1) artBlend (g, box, pv, v); else artExport (g, box, pv, v);
        });
    };

    wideCard (0, "I THE SPLIT", "how it is cut", art (0));
    modeRows = custom (0, std::make_unique<ModeRows> (p), 6 * 30);

    wideCard (0, "II THE BLEND", "what comes back", art (1));
    row (0, pMix, "Mix");
    row (0, pOutput, "Output");
    choices (0, pQuality, 3);

    wideCard (0, "III THE EXPORT", "each stream a file", art (2));
    choices (0, pExport, 1, 24);
    exportCard = custom (0, std::make_unique<ExportCard> ([this] { typed.sendCommand (0); },
                                                          [this] { return set.files(); },
                                                          [this] { return sound.seconds() > 0.0f && set.busy(); },
                                                          [this] (const std::vector<juce::File>& f) { set.keep (f); }), 120);

    wideCard (0, "IV THE STREAMS", "gain, pan, mute and solo", {}, 2);
    strips = custom (0, std::make_unique<StreamStrips> (p, map), 224);

    finish();
}

void TemperEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    const int mode = juce::jlimit (0, kNumModes - 1, juce::roundToInt (typed.getParam (pMode)));
    labels.add ("MODE"); values.add (kModeNames[mode]);
    labels.add ("SOUND");
    if (msgTicks > 0 && msg.isNotEmpty()) values.add (msg);
    else values.add (sound.hasSound() ? sound.soundName() + " " + juce::String (sound.seconds(), 1) + " s, " + (set.busy() ? "rendering..." : "stems ready") : juce::String ("none kept"));
    rightLabel = "DELAY";
    const int q = juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pQuality)));
    rightValue = juce::String (q == 0 ? 21 : (q == 1 ? 43 : 85)) + " ms";
}

void TemperEditor::tick()
{
    const int mode = juce::jlimit (0, kNumModes - 1, juce::roundToInt (typed.getParam (pMode)));
    if (modeRows != nullptr) modeRows->setMode (mode);
    if (strips != nullptr) strips->update (mode);
    if (map.hasView())
    {
        const auto& v = map.currentView();
        const bool changed = sound.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures) sound.captured();
        lastCaptures = v.captures;
        set.poll (changed, sound.hasSound());
        if (exportCard != nullptr)
            exportCard->setStatus (sound.hasSound() ? sound.soundName() + ", " + juce::String (sound.seconds(), 1) + " s" : juce::String ("ARM INPUT and play a sound, or drop a file on the screen: its streams are made for you to drag out."),
                                   v.armed || v.recording, v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT"));
    }
    if (msgTicks > 0) --msgTicks;
}
