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
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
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
        "Revenant is the classic reverse reverb: it reverses your sound, puts a reverb on it, lets that ring out, and reverses it back. The swell starts before the sound, builds into it, and carries on under the whole sound.\n\n"
        "Render (the default): press ARM INPUT and play your sound once (or drop a file). It is rendered 100 % wet, the whole sound, and ready to drag out: lay your sound on it where the file says it starts (the Tail Length in). AUDITION plays the sound with its swell on the track. The track itself passes straight through, with no delay.\n\n"
        "Live: the look-ahead works on the track itself. The plugin delays everything by the Look-ahead and tells your host, which moves the other tracks to match, so it works in playback and when you bounce, but not for monitoring while you record. The look-ahead has to hold the phrase, its tail and the pause: the tail and the longest phrase are shortened for you if not.\n\n"
        "Tail Length is the reverb time. Swell Pitch drops (or lifts) the swell (0 is the classic); Shimmer adds an octave-up ghost choir; Tone, Curve, Width and Size shape it; Gap leaves a breath of silence before the sound. Pause is the quiet that ends a phrase.\n\n"
        "You can also drop a sound file on the disc (or LOAD FILE) instead of recording it.";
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
    const auto& P = sk::rite::cardOrPal();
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
    g.drawLine (c.x + 110.0f, c.y - 66.0f, c.x + 110.0f, c.y + 30.0f, 1.2f);

    g.setFont (cinzel (10.0f).withExtraKerningFactor (0.15f));
    g.setColour (P.accent);
    const char* const names[3] = { "LISTENING", "GATHERING", "BUILDING THE SWELL" };
    const bool tension = param (pMode) > 1.5f, live = ! tension && param (pMode) > 0.5f;
    juce::String label = tension ? (view.recording ? juce::String ("RECORDING") : view.armed ? juce::String ("ARMED: PLAY SOMETHING") : view.playing ? juce::String ("BUILDING TENSION") : view.hasSound ? juce::String ("TENSION READY") : juce::String ("ARM INPUT OR DROP A SOUND")) : live ? juce::String (names[juce::jlimit (0, 2, view.state)])
        : (view.recording ? juce::String ("RECORDING") : view.armed ? juce::String ("ARMED: PLAY SOMETHING") : view.playing ? juce::String ("AUDITIONING") : view.hasSound ? juce::String ("RENDER READY") : juce::String ("ARM INPUT OR DROP A SOUND"));
    g.drawText (label, juce::Rectangle<float> (c.x - 115.0f, c.y + 54.0f, 230.0f, 14.0f), juce::Justification::centred, false);
    g.setColour (P.dim);
    g.setFont (cinzel (9.0f).withExtraKerningFactor (0.2f));
    g.drawText (tension ? juce::String ("TENSION") : "LOOK-AHEAD " + juce::String (view.lookSec, 1) + " S", juce::Rectangle<float> (c.x - 100.0f, c.y - 84.0f, 200.0f, 12.0f), juce::Justification::centred, false);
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
          // the classic: reverse the sound, reverb it, reverse it. 100 % wet, the whole sound; the sound belongs 'soundStart' in
          std::vector<float> prm (s.params.begin(), s.params.begin() + kNumParams);
          if (prm[pMode] > 1.5f)
          {
              // Tension (Gallows, folded in): the whole take, the build only and the blow only, from your sound
              static const char* const names[3] = { "tension (build and blow)", "build only", "blow only" };
              for (int part = 0; part < 3; ++part)
              {
                  std::vector<float> tl, tr;
                  if (! rev::ten::renderTake (src.data(), len, s.rate, prm.data(), 1u, part, tl, tr, &cancel)) return false;
                  out.labels.push_back (names[part]);
                  out.L.push_back (std::move (tl)); out.R.push_back (std::move (tr));
              }
              return true;
          }
          std::vector<float> L, R; int soundStart = 0;
          if (! rev::renderWet (src.data(), len, s.rate, prm.data(), L, R, soundStart, &cancel)) return false;
          const float pk = [&] { float m = 1.0e-9f; for (size_t i = 0; i < L.size(); ++i) m = juce::jmax (m, juce::jmax (std::abs (L[i]), std::abs (R[i]))); return m; }();
          if (pk > 0.98f) for (size_t i = 0; i < L.size(); ++i) { L[i] *= 0.98f / pk; R[i] *= 0.98f / pk; }
          out.labels.push_back ("wet (sound starts at " + juce::String (soundStart / s.rate, 2) + " s)");
          out.L.push_back (std::move (L)); out.R.push_back (std::move (R));
          return true;
      })
{
    setStage (stage);
    sk::rite::dialsOnCard() = true;
    enableLightMode (revenantPalette);   // the Light mode row, first in the settings

    revNodes = { node (pSwell,   "Tail",     0.0f),  node (pSource,  "Phrase",  45.0f), node (pSize,    "Size",    90.0f), node (pPitch,   "Pitch",  135.0f),
                 node (pShimmer, "Shimmer", 180.0f), node (pDark,    "Tone",   225.0f), node (pCurve,   "Curve",  270.0f), node (pGap,     "Gap",    315.0f) };
    tenNodes = { node (pTLength, "Length",    0.0f), node (pTShape,  "Shape",   45.0f), node (pTHush,   "Hush",    90.0f), node (pTAfter,   "Aftermath", 135.0f),
                 node (pTOpen,   "Open",    180.0f), node (pTClosed, "Closed", 225.0f), node (pTSag,    "Sag",    270.0f), node (pTPulse,   "Pulse",   315.0f) };

    armButton = button ("ARM INPUT", [this] { typed.sendCommand (cmdArm); });
    armButton->setTooltip ("Arm, then play your sound once on the track: it is recorded and rendered 100 % wet, ready to drag out. Click again to cancel.");
    playButton = button ("AUDITION", [this] { typed.sendCommand (cmdPlay); });
    playButton->setTooltip ("Hear the sound with its reverse reverb on the track (again to stop).");
    modeButton = settingButton ("MODE: RENDER", [this]
    {
        auto* prm = proc.state->getParameter (proc.info (pMode).id);
        if (prm == nullptr) return;
        prm->beginChangeGesture();
        prm->setValueNotifyingHost ((float) (((int) std::lround (proc.getParam (pMode)) + 1) % 3) / 2.0f);   // Render, Live, Tension
        prm->endChangeGesture();
    });
    modeButton->setTooltip ("Render: arm, play your sound once, drag out the render. Live: the look-ahead works on the track itself (it delays the track). Tension: a build, a hush and your own sound as the blow (Gallows, folded in).");
    soloButton = settingButton ("SWELL ONLY: OFF", [this]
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
    chip.setTooltip ("Drag out the 100 % wet reverse reverb of your sound (the sound belongs where the file name says). Right-click to save a copy.");
    setDragSet (chip);

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (sound.load (f, err)) { msg = "Raised: " + f.getFileNameWithoutExtension(); typed.sendCommand (cmdPlay); }
        else msg = err;
        msgTicks = 30;
    };

    setting (pLook, "Look-ahead");
    setting (pTPulseDepth, "Pulse depth");
    setting (pTTone, "Aftermath tone");
    setting (pTBuildLvl, "Build level");
    setting (pTBlowLvl, "Blow level");
    setting (pWidth, "Width");
    setting (pSens, "Sensitivity");
    setting (pPause, "Pause");
    setting (pVoice, "Voice");
    setting (pLevel, "Swell level");
    setting (pOutput, "Output");
    settingButton ("LOAD FILE", [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) { msg = e; msgTicks = 30; } }); });
    settingButton ("FORGET SOUND", [this] { sound.forget(); });
}

void RevenantEditor::tick()
{
    if (stage.haveView)
    {
        const auto& v = stage.view;
        const bool changed = sound.poll (v.memVersion);
        if (changed) stage.wave = sound.wave();
        if (lastCaptures >= 0 && v.captures != lastCaptures) { sound.captured(); stage.wave = sound.wave(); }
        lastCaptures = v.captures;
        set.poll (changed, sound.hasSound());
        armButton->setToggleState (v.armed || v.recording, juce::dontSendNotification);
        armButton->setButtonText (v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT"));
        playButton->setToggleState (v.playing, juce::dontSendNotification);
    }
    const int modeNow = (int) std::lround (proc.getParam (pMode));
    if (modeButton != nullptr) modeButton->setButtonText (modeNow == 2 ? "MODE: TENSION" : (modeNow == 1 ? "MODE: LIVE" : "MODE: RENDER"));
    for (auto* n : revNodes) if (n != nullptr) n->setVisible (modeNow != 2);
    for (auto* n : tenNodes) if (n != nullptr) n->setVisible (modeNow == 2);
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
    if (proc.getParam (pMode) > 1.5f)
    {
        if (v.recording) { s = "Recording... (it stops when you stop playing)"; return; }
        if (v.armed) { s = "Armed: play your sound on the track"; return; }
        if (! sound.hasSound()) { s = "Press ARM INPUT and play something, or drop a sound on the disc"; return; }
        s = "Tension: " + sound.soundName() + " is the blow   .   " + (set.busy() ? "rendering the three takes..." : "full, build-only and blow-only takes ready: drag them out");
        return;
    }
    if (proc.getParam (pMode) < 0.5f)
    {
        if (v.recording) { s = "Recording... (it stops when you stop playing)"; return; }
        if (v.armed) { s = "Armed: play your sound on the track"; return; }
        if (! sound.hasSound()) { s = "Press ARM INPUT and play something, or drop a sound on the disc"; return; }
        s = "Sound: " + sound.soundName() + "  (" + juce::String (sound.seconds(), 2) + " s)   .   " + (set.busy() ? "raising it..." : "100 % wet render ready: drag it out");
        return;
    }
    s = juce::String (v.phrases) + " phrases   .   latency " + juce::String (v.lookSec, 1) + " s (your host compensates)   .   "
        + (sound.hasSound() ? (set.busy() ? juce::String ("raising your sound...") : juce::String ("render ready")) : juce::String ("drop a sound to render it"));
}
