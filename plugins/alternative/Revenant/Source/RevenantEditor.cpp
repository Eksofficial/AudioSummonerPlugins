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
        "RENDER (the default): press ARM INPUT and play your sound once (or drop a file, or LOAD). It is rendered 100 % wet, the whole sound, and ready to drag out: lay your sound on it where the file says it starts (the Tail in). AUDITION plays the sound with its swell on the track.\n\n"
        "LIVE: the look-ahead works on the track itself. The plugin delays everything by the Look-ahead and tells your host, which moves the other tracks to match, so it works in playback and when you bounce, but not for monitoring while you record. The Look-ahead has to hold the longest phrase, its tail and the Pause.\n\n"
        "TENSION: a build, a hush and your own sound as the blow. It drags out three files: the whole take, the build and the blow.\n\n"
        "The Swell plate shapes Render and Live, the Tension plate shapes Tension; the one that does nothing now is dimmed. Look-ahead, Phrase, Pause and Sensitivity belong to Live.";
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
    const auto& P = sk::rite::pal();
    const auto c = mid();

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
    g.drawText (tension ? juce::String ("TENSION") : proc.getParam (pMode) < 0.5f ? juce::String ("RENDER") : "LOOK-AHEAD " + juce::String (view.lookSec, 1) + " S", juce::Rectangle<float> (c.x - 100.0f, c.y - 84.0f, 200.0f, 12.0f), juce::Justification::centred, false);
    if (dropping)
    {
        g.setColour (P.ink);
        g.setFont (cinzel (13.0f).withExtraKerningFactor (0.2f));
        g.drawText ("DROP TO RAISE THE DEAD", juce::Rectangle<float> (c.x - 150.0f, c.y - 8.0f, 300.0f, 20.0f), juce::Justification::centred, false);
    }
}

//==============================================================================
RevenantModes::RevenantModes (RevenantProcessor& p) : typed (p)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip (p.paramHelp (pMode));
}

juce::Rectangle<float> RevenantModes::tile (int i) const
{
    const float w = ((float) getWidth() - 12.0f) / 3.0f;
    return juce::Rectangle<float> ((float) i * (w + 6.0f), 0.0f, w, (float) getHeight()).reduced (1.0f);
}

void RevenantModes::mouseDown (const juce::MouseEvent& e)
{
    const int i = at (e.position);
    if (i >= 0) { sk::rite::wide::setOnce (typed, pMode, (float) i); follow(); }
}

void RevenantModes::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    static const char* const what[3] = { "arm, play once, drag out the swell", "the swell on the track itself (it delays it)", "a build, a hush, and your sound as the blow" };
    const int cur = (int) std::lround (typed.getParam (pMode));
    for (int i = 0; i < 3; ++i)
    {
        const auto r = tile (i);
        const bool on = i == cur, over = i == hover;
        g.setColour (on ? P.accent.withAlpha (0.26f) : P.panel); grimoire::fillBox (g, r, 5.0f);
        g.setColour (on || over ? P.accent : P.line); grimoire::drawBox (g, r, 5.0f, on ? 1.8f : 1.0f);
        g.setColour (on || over ? P.ink : P.dim); g.setFont (sk::rite::cinzel (14.0f).withExtraKerningFactor (0.14f));
        g.drawText (juce::String (kModeNames[i]).toUpperCase(), r.withHeight (28.0f), juce::Justification::centred, false);
        g.setColour (on ? P.accent2 : P.dim); g.setFont (sk::rite::mono (10.5f, 0.0f));
        g.drawFittedText (what[i], r.withTrimmedTop (25.0f).withTrimmedBottom (4.0f).toNearestInt(), juce::Justification::centred, 1, 0.9f);
    }
}

//==============================================================================
RevenantEditor::RevenantEditor (RevenantProcessor& p)
    : Window (p, sk::rite::wide::spec ("Revenant", kAbout, drawMark, "the reverb arrives first")), typed (p), modes (p), stage (p), sound (p, Dsp::kMaxSeconds),
      set (p, "Revenant", [&p] (const sk::rite::TakeSet<RevenantProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<RevenantProcessor>::Out& out)
      {
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const int srcLen = juce::jmin ((int) s.meta[2], (int) s.audio.size());
          const int len = juce::jmax (1, (int) (srcLen / ratio));
          if (len < 100) return false;
          std::vector<float> src ((size_t) len);
          if (std::abs (ratio - 1.0) < 1.0e-6) std::copy (s.audio.begin(), s.audio.begin() + len, src.begin());   // the very samples the engine holds
          else sk::resampleSinc (s.audio.data(), srcLen, ratio, src.data(), len);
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
          {   // AUDITION plays this very take, with your sound on top
              auto t = std::make_shared<rev::Take>();
              t->L = L; t->R = R; t->start = soundStart; t->len = len; t->rate = s.rate; t->mark = rev::Take::markOf (src.data(), len);
              p.engineForUi().offerTake (std::move (t));
          }
          out.labels.push_back ("wet (sound starts at " + juce::String (soundStart / s.rate, 2) + " s)");
          out.L.push_back (std::move (L)); out.R.push_back (std::move (R));
          return true;
      })
{
    enableLightMode (revenantPalette);   // the Light mode row, first in the settings
    at (modes, { 20, 72, 840, 48 });
    setStage (stage);
    at (stage, { 20, 128, 288, 268 });

    plateAt ({ 20, 404, 288, 160 }, "YOUR SOUND");
    at (soundName, { 28, 429, 272, 20 });
    armButton = key ("ARM INPUT", { 30, 451, 130, 30 }, [this] { typed.sendCommand (cmdArm); }, "Arm, then play your sound once on the track: it is recorded and rendered, ready to drag out. Click again to cancel.");
    playButton = key ("AUDITION", { 168, 451, 130, 30 }, [this] { audition(); }, "Hear your sound with its swell on the track, the whole of it (again to stop).");
    key ("LOAD", { 30, 485, 130, 26 }, [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) say (e); }); }, "Load a sound file (or drop one on the disc).");
    forgetButton = key ("FORGET", { 168, 485, 130, 26 }, [this] { sound.forget(); }, "Forget the sound kept here.");

    static const struct { int param; const char* label; } sw[7] = { { pSwell, "Tail" }, { pSize, "Size" }, { pPitch, "Pitch" }, { pShimmer, "Shimmer" }, { pDark, "Tone" }, { pCurve, "Curve" }, { pGap, "Gap" } };
    static const struct { int param; const char* label; } te[8] = { { pTLength, "Length" }, { pTShape, "Shape" }, { pTHush, "Hush" }, { pTAfter, "Aftermath" }, { pTOpen, "Open" }, { pTClosed, "Closed" }, { pTSag, "Sag" }, { pTPulse, "Pulse" } };
    constexpr int X = 330, W2 = 254, X2 = X + W2 + 12;
    plateAt ({ 320, 128, 540, 146 }, "THE SWELL");
    for (int i = 0; i < 7; ++i) swell.push_back (dial (sw[i].param, sw[i].label, 320 + 540 * (2 * i + 1) / 14, 156));
    swell.push_back (level (pLevel, "Swell level", { X, 246, W2, 24 }));
    swell.push_back (level (pWidth, "Width", { X2, 246, W2, 24 }));

    plateAt ({ 320, 282, 540, 170 }, "TENSION");
    for (int i = 0; i < 8; ++i) tension.push_back (dial (te[i].param, te[i].label, 320 + 540 * (2 * i + 1) / 16, 308, 66));
    tension.push_back (level (pTPulseDepth, "Pulse depth", { X, 399, W2, 24 }));
    tension.push_back (level (pTTone, "After tone", { X2, 399, W2, 24 }));
    tension.push_back (level (pTBuildLvl, "Build level", { X, 424, W2, 24 }));
    tension.push_back (level (pTBlowLvl, "Blow level", { X2, 424, W2, 24 }));

    plateAt ({ 320, 460, 540, 104 }, "THE TRACK");
    at (lookName, { X2 - 72, 464, 72, 24 });
    live.push_back (&lookName);
    live.push_back (choice (pLook, { X2, 464, W2, 24 }, false));
    live.push_back (level (pSource, "Phrase", { X, 490, W2, 24 }));
    live.push_back (level (pPause, "Pause", { X2, 490, W2, 24 }));
    track.push_back (level (pVoice, "Voice", { X, 514, W2, 24 }));
    live.push_back (level (pSens, "Sensitivity", { X2, 514, W2, 24 }));
    track.push_back (flip ("SWELL ONLY", pSolo, { X, 539, W2, 21 }));
    level (pOutput, "Output", { X2, 538, W2, 24 });

    chip.readyText = "DRAG THE RENDER";
    chip.busyText = "RAISING...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag out the 100 % wet reverse reverb of your sound (the sound belongs where the file name says); in Tension the whole take, the build and the blow. Right-click to save a copy.");
    setDragSet (chip);
    at (chip, { 30, 516, 268, 38 });

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (sound.load (f, err)) { say ("Raised: " + f.getFileNameWithoutExtension()); if (pick (pMode) != mLive) wantPlay = 6; }
        else say (err);
    };
    outputSettings();
    finish();
}

void RevenantEditor::audition()
{
    if (stage.haveView && stage.view.playing) { typed.sendCommand (cmdPlay); return; }   // (stops it)
    if (wantPlay > 0) { wantPlay = 0; return; }
    if (pick (pMode) == mTension || ! set.busy()) typed.sendCommand (cmdPlay); else wantPlay = 1;
}

void RevenantEditor::follow()
{
    using sk::rite::wide::setEnabledLook;
    modes.follow();
    if (stage.haveView)
    {
        const auto& v = stage.view;
        const bool changed = sound.poll (v.memVersion);
        if (changed) stage.wave = sound.wave();
        if (lastCaptures >= 0 && v.captures != lastCaptures) { sound.captured(); stage.wave = sound.wave(); }
        lastCaptures = v.captures;
        set.poll (changed, sound.hasSound());
        armButton->setToggleState (v.armed || v.recording, juce::dontSendNotification);
        words (armButton, v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT"));
        playButton->setToggleState (v.playing, juce::dontSendNotification);
        if (wantPlay > 0)   // pressed while the render is still being made: it starts when that is ready
        {
            if (v.armed || v.recording || pick (pMode) == mLive) wantPlay = 0;
            else if (wantPlay > 1) --wantPlay;
            else if (pick (pMode) == mTension || ! set.busy()) { wantPlay = 0; if (sound.hasSound()) typed.sendCommand (cmdPlay); }
        }
        words (playButton, v.playing ? "STOP" : (wantPlay > 0 ? "RAISING..." : "AUDITION"));
    }
    const int m = pick (pMode);
    const bool has = sound.hasSound();
    chip.readyText = m == mTension ? "DRAG THE THREE TAKES" : "DRAG THE RENDER";
    soundName.show (has ? sound.soundName() + "  (" + juce::String (sound.seconds(), 2) + " s)" : juce::String ("none yet: arm, load or drop one"), has);
    setEnabledLook (*forgetButton, has);
    setEnabledLook (*playButton, has && m != mLive);   // (the audition is not heard in Live)
    for (auto* c : swell) setEnabledLook (*c, m != mTension);
    for (auto* c : track) setEnabledLook (*c, m != mTension);
    for (auto* c : tension) setEnabledLook (*c, m == mTension);
    for (auto* c : live) setEnabledLook (*c, m == mLive);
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
