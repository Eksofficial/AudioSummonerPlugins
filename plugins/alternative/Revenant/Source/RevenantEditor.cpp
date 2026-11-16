#include "RevenantEditor.h"
#include <algorithm>
#include <cmath>

using namespace rev;
using sk::rite::kPi;

namespace
{
    void revenantPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff131622);
        P.line = juce::Colour (0xff2a3050);
        P.ink = juce::Colour (0xffe6edf7);
        P.dim = juce::Colour (0xff8794b8);
        P.accent = juce::Colour (0xff8f7bff);
        P.accent2 = juce::Colour (0xffbfeaff);
        P.glow = juce::Colour (0xff6ad7ff);
    }

    // the mark beside the title: a swell rising to a bar
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        for (int i = 0; i < 5; ++i)
        {
            const float h = r.getHeight() * (0.2f + 0.16f * (float) i), x = r.getX() + r.getWidth() * (float) i / 5.0f;
            g.drawLine (x, r.getBottom(), x, r.getBottom() - h, 1.6f);
        }
        g.drawLine (r.getRight(), r.getY(), r.getRight(), r.getBottom(), 2.2f);
    }

    const char* const kAbout =
        "Revenant puts a swell in front of every phrase: the reverb of the phrase's first moments, played backwards, so it builds up and breaks into the voice. It is the dark rise before a lich speaks.\n\n"
        "To see a phrase's start before it is played, the plugin delays everything by the Look-ahead and tells your host, which moves the other tracks to match. Because of that it works in playback and when you bounce, but not for monitoring while you record. Pick a Look-ahead longer than the Swell plus the Source (the swell is shortened for you if not).\n\n"
        "The Swell Pitch drops (or lifts) the swell; Shimmer adds an octave-up ghost choir; Tone, Curve, Width and Size shape it; Gap leaves a breath of silence before the first word. Pause is the quiet that makes a new phrase.\n\n"
        "No live feed? Drop a sound on the disc (or LOAD FILE): it is rendered with its swell in the background, a version with the voice and a swell-only layer, and you drag them out.";
}

juce::AudioProcessorEditor* RevenantTraits::createEditor (sk::SkProcessorBase& p)
{
    revenantPalette();
    return sk::rite::makeEditor<RevenantEditor> (static_cast<RevenantProcessor&> (p));
}

//==============================================================================
RevenantStage::RevenantStage (RevenantProcessor& p) : Stage (p), typed (p) {}

void RevenantStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

void RevenantStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    stateSm += ((float) view.state - stateSm) * 0.2f;
}

void RevenantStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto c = centre();

    glow (g, c, 140.0f, P.accent, 0.05f + 0.18f * levelSm + 0.05f * stateSm);
    g.setColour (P.panel.withAlpha (0.85f));
    g.fillEllipse (c.x - 126.0f, c.y - 126.0f, 252.0f, 252.0f);
    g.setColour (P.line.withAlpha (0.7f));
    g.drawEllipse (c.x - 126.0f, c.y - 126.0f, 252.0f, 252.0f, 1.0f);

    // the strip of time (clipped to the disc)
    juce::Path disc; disc.addEllipse (c.x - 124.0f, c.y - 124.0f, 248.0f, 248.0f);
    g.saveState();
    g.reduceClipRegion (disc);
    const float x0 = c.x - 124.0f, w = 248.0f, mid = c.y;
    const int n = (int) view.swell.size();
    for (int i = 0; i < n; ++i)
    {
        const float x = x0 + w * (float) i / (float) n, cw = w / (float) n * 0.78f;
        const float sv = view.swell[(size_t) i], vv = view.voice[(size_t) i];
        if (sv > 0.002f)
        {
            g.setColour (P.accent.withAlpha (0.35f + 0.6f * sv));
            const float h = 6.0f + 82.0f * std::sqrt (sv);
            g.fillRoundedRectangle (x, mid - h, cw, h * 2.0f, cw * 0.4f);
        }
        if (vv > 0.002f)
        {
            g.setColour (P.accent2.withAlpha (0.35f + 0.55f * vv));
            const float h = 3.0f + 46.0f * std::sqrt (vv);
            g.fillRoundedRectangle (x, mid - h, cw, h * 2.0f, cw * 0.4f);
        }
    }
    g.restoreState();
    g.setColour (P.glow.withAlpha (0.7f));
    g.drawLine (c.x + 110.0f, c.y - 100.0f, c.x + 110.0f, c.y + 100.0f, 1.2f);

    g.setFont (cinzel (10.0f).withExtraKerningFactor (0.3f));
    g.setColour (P.accent);
    const char* const names[3] = { "LISTENING", "GATHERING", "BUILDING THE SWELL" };
    g.drawText (names[juce::jlimit (0, 2, view.state)], juce::Rectangle<float> (c.x - 100.0f, c.y + 96.0f, 200.0f, 14.0f), juce::Justification::centred, false);
    g.setColour (P.dim);
    g.setFont (cinzel (9.0f).withExtraKerningFactor (0.2f));
    g.drawText ("LOOK-AHEAD " + juce::String (view.lookSec, 1) + " S", juce::Rectangle<float> (c.x - 100.0f, c.y - 114.0f, 200.0f, 12.0f), juce::Justification::centred, false);
    if (dropping)
    {
        g.setColour (P.ink);
        g.setFont (cinzel (13.0f).withExtraKerningFactor (0.2f));
        g.drawText ("DROP TO RAISE THE DEAD", juce::Rectangle<float> (c.x - 150.0f, c.y - 8.0f, 300.0f, 20.0f), juce::Justification::centred, false);
    }
}

//==============================================================================
RevenantEditor::RevenantEditor (RevenantProcessor& p)
    : Editor (p, { "Revenant", kAbout, drawMark }), typed (p), stage (p), sound (p, Dsp::kMaxSeconds),
      set (p, "Revenant", [] (const sk::rite::TakeSet<RevenantProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<RevenantProcessor>::Out& out)
      {
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const int srcLen = juce::jmin ((int) s.meta[2], (int) s.audio.size());
          const int len = juce::jmax (1, (int) (srcLen / ratio));
          if (len < 100) return false;
          std::vector<float> src ((size_t) len);
          sk::resampleSinc (s.audio.data(), srcLen, ratio, src.data(), len);
          for (int take = 0; take < 2; ++take)
          {
              if (cancel.load()) return false;
              rev::Dsp d;
              d.prepare (s.rate);
              std::vector<float> prm (s.params.begin(), s.params.begin() + kNumParams);
              prm[(size_t) pSolo] = take == 1 ? 1.0f : 0.0f;
              d.setParams (prm.data());
              const int look = d.getLatencySamples();
              const int pre = d.effectiveSwellSamples() + (int) (prm[(size_t) pGap] * 0.001 * s.rate) + (int) (0.5 * s.rate);
              const int tail = (int) (1.0 * s.rate);
              std::vector<float> L, R; L.reserve ((size_t) (pre + len + tail)); R.reserve ((size_t) (pre + len + tail));
              double o[8];
              const int total = look + pre + len + tail;
              for (int i = 0; i < total; ++i)
              {
                  if ((i & 0xffff) == 0 && cancel.load()) return false;
                  const int k = i - pre;
                  const double x = (k >= 0 && k < len) ? src[(size_t) k] : 0.0;
                  d.process (x, x, o);
                  if (i >= look) { L.push_back ((float) o[0]); R.push_back ((float) o[1]); }
              }
              float pk = 1.0e-9f;
              for (size_t i = 0; i < L.size(); ++i) pk = juce::jmax (pk, juce::jmax (std::abs (L[i]), std::abs (R[i])));
              if (pk > 0.98f) for (size_t i = 0; i < L.size(); ++i) { L[i] *= 0.98f / pk; R[i] *= 0.98f / pk; }
              out.labels.push_back (take == 0 ? "voice and swell" : "swell only");
              out.L.push_back (std::move (L)); out.R.push_back (std::move (R));
          }
          return true;
      })
{
    setStage (stage);

    node (pSwell,   "Swell",    0.0f);
    node (pSource,  "Source",  45.0f);
    node (pSize,    "Size",    90.0f);
    node (pPitch,   "Pitch",  135.0f);
    node (pShimmer, "Shimmer", 180.0f);
    node (pDark,    "Tone",   225.0f);
    node (pCurve,   "Curve",  270.0f);
    node (pGap,     "Gap",    315.0f);

    soloButton = button ("SWELL ONLY: OFF", [this]
    {
        auto* prm = proc.state->getParameter (proc.info (pSolo).id);
        if (prm == nullptr) return;
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (proc.getParam (pSolo) > 0.5f ? 0.0f : 1.0f);
        prm->endChangeGesture();
    });
    soloButton->setTooltip ("Plays only the swells: a bed to layer under your own recording of the line.");

    chip.readyText = "DRAG THE RENDER";
    chip.busyText = "RAISING...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag out your dropped sound with its swells: one with the voice, one swell only. Right-click to save a copy.");
    setDragSet (chip);

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (sound.load (f, err)) msg = "Raised: " + f.getFileNameWithoutExtension();
        else msg = err;
        msgTicks = 30;
    };

    setting (pLook, "Look-ahead");
    setting (pWidth, "Width");
    setting (pSens, "Sensitivity");
    setting (pPause, "Pause");
    setting (pVoice, "Voice");
    setting (pLevel, "Swell level");
    setting (pSolo, "Swell only");
    setting (pOutput, "Output");
    settingButton ("LOAD FILE", [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) { msg = e; msgTicks = 30; } }); });
    settingButton ("FORGET SOUND", [this] { sound.forget(); });
}

void RevenantEditor::tick()
{
    if (stage.haveView)
    {
        const bool changed = sound.poll (stage.view.memVersion);
        if (changed) stage.wave = sound.wave();
        set.poll (changed, sound.hasSound());
    }
    const bool solo = proc.getParam (pSolo) > 0.5f;
    if (soloButton != nullptr)
    {
        soloButton->setButtonText (solo ? "SWELL ONLY: ON" : "SWELL ONLY: OFF");
        soloButton->setToggleState (solo, juce::dontSendNotification);
    }
    if (msgTicks > 0) --msgTicks;
}

void RevenantEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    const auto& v = stage.view;
    s = juce::String (v.phrases) + " phrases   .   latency " + juce::String (v.lookSec, 1) + " s (your host compensates)   .   "
        + (sound.hasSound() ? (set.busy() ? juce::String ("raising your sound...") : juce::String ("render ready")) : juce::String ("drop a sound to render it"));
}
