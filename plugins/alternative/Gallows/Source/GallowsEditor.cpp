#include "GallowsEditor.h"
#include <algorithm>
#include <cmath>

using namespace gal;
using sk::rite::kPi;

namespace
{
    void gallowsPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff1a1210);
        P.line = juce::Colour (0xff3a2a26);
        P.ink = juce::Colour (0xffe8dfcd);
        P.dim = juce::Colour (0xffa8977c);
        P.accent = juce::Colour (0xffc0503f);
        P.accent2 = juce::Colour (0xffe3a15a);
        P.glow = juce::Colour (0xfff7e3c0);
    }

    // the mark beside the title: a post, a beam and a rope with a small loop
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        const float x0 = r.getX() + r.getWidth() * 0.2f, x1 = r.getX() + r.getWidth() * 0.8f;
        g.drawLine (x0, r.getBottom(), x0, r.getY(), 2.0f);
        g.drawLine (x0, r.getY() + 1.0f, x1, r.getY() + 1.0f, 2.0f);
        g.drawLine (x1, r.getY() + 1.0f, x1, r.getY() + r.getHeight() * 0.5f, 1.2f);
        g.drawEllipse (x1 - 3.0f, r.getY() + r.getHeight() * 0.5f, 6.0f, 7.0f, 1.2f);
    }

    const char* const kAbout =
        "Gallows makes any sound hold its breath before the blow lands.\n\n"
        "Press ARM INPUT and play your sound once on the track (or drop a file on the disc). Gallows builds it over Length: the filter closes, the pitch sags like a slowing tape, a pulse quickens and deepens and the level rises. Then comes the Hush: the sound falls away and the quiet holds. Then the blow: a sub drop, a thump, your own sound at full brightness, and the aftermath, a dark room ringing out.\n\n"
        "AUDITION plays it on the track. SNAP jumps straight to the blow. The track itself passes straight through the rest of the time, with no delay.\n\n"
        "Drag the take out: the full stroke, the build only (it ends where the blow would land) and the blow only (it starts at the blow). A game cannot know when a blow lands, so it needs the two halves apart.\n\n"
        "Shape curves the build: low changes early and settles, high waits and then rushes. Hush is the silence before the blow. Impact is its weight. Aftermath is how long it rings. The drawer holds the filter, the pitch sag, the pulse, the sub note and the levels.";
}

juce::AudioProcessorEditor* GallowsTraits::createEditor (sk::SkProcessorBase& p)
{
    gallowsPalette();
    return sk::rite::makeEditor<GallowsEditor> (static_cast<GallowsProcessor&> (p));
}

//==============================================================================
GallowsStage::GallowsStage (GallowsProcessor& p) : Stage (p), typed (p) {}

void GallowsStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

void GallowsStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    posSm += (view.pos - posSm) * 0.5f;
}

void GallowsStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto c = centre();

    glow (g, c, 140.0f, view.blow ? P.accent2 : P.accent, 0.05f + 0.2f * levelSm);
    g.setColour (P.panel.withAlpha (0.85f));
    g.fillEllipse (c.x - 126.0f, c.y - 126.0f, 252.0f, 252.0f);
    g.setColour (P.line.withAlpha (0.7f));
    g.drawEllipse (c.x - 126.0f, c.y - 126.0f, 252.0f, 252.0f, 1.0f);

    juce::Path disc; disc.addEllipse (c.x - 124.0f, c.y - 124.0f, 248.0f, 248.0f);
    g.saveState();
    g.reduceClipRegion (disc);
    const float x0 = c.x - 108.0f, w = 216.0f, yBase = c.y + 40.0f, hgt = 96.0f;

    // the curve: the arc over Length (it follows Shape), the hush as a gap, then the blow and its tail
    const float length = param (pLength), hush = param (pHush) * 0.001f, after = param (pAfter);
    const float total = std::max (0.01f, length + after);
    const float snapX = x0 + w * (length / total);
    const float hushLen = std::min (hush, std::max (0.0f, length - 0.5f));
    const float buildEndX = x0 + w * ((length - hushLen) / total);
    const float k = std::pow (2.0f, (param (pShape) * 0.01f - 0.5f) * 3.2f);
    juce::Path build;
    const int steps = 64;
    for (int i = 0; i <= steps; ++i)
    {
        const float u = (float) i / (float) steps, a = std::pow (u, k);
        const float x = x0 + (buildEndX - x0) * u, y = yBase - hgt * (0.12f + 0.68f * a);
        if (i == 0) build.startNewSubPath (x, y); else build.lineTo (x, y);
    }
    g.setColour (P.accent.withAlpha (0.85f));
    g.strokePath (build, juce::PathStrokeType (2.0f));
    // the hush: a dotted line at the floor
    g.setColour (P.dim.withAlpha (0.6f));
    for (float x = buildEndX; x < snapX; x += 6.0f) g.fillRect (x, yBase - 1.0f, 3.0f, 1.5f);
    // the blow: a spike and a falling tail
    const float imp = param (pImpact) * 0.01f;
    juce::Path blow;
    blow.startNewSubPath (snapX, yBase);
    blow.lineTo (snapX, yBase - hgt * (0.3f + 0.7f * imp));
    for (int i = 1; i <= 24; ++i)
    {
        const float u = (float) i / 24.0f;
        blow.lineTo (snapX + (x0 + w - snapX) * u, yBase - hgt * (0.3f + 0.7f * imp) * std::exp (-4.0f * u));
    }
    g.setColour (P.accent2.withAlpha (0.9f));
    g.strokePath (blow, juce::PathStrokeType (2.0f));
    g.setColour (P.line.withAlpha (0.9f));
    g.drawLine (x0, yBase, x0 + w, yBase, 1.0f);

    // the marker while auditioning
    if (view.playing)
    {
        const float mx = x0 + w * std::min (1.0f, posSm);
        g.setColour (P.glow.withAlpha (0.9f));
        g.drawLine (mx, yBase - hgt, mx, yBase + 6.0f, 1.4f);
    }
    // the recent output as small columns under the line
    const int n = (int) view.hist.size();
    for (int i = 0; i < n; ++i)
    {
        const float x = c.x - 80.0f + 160.0f * (float) i / (float) n, v = view.hist[(size_t) i];
        if (v > 0.01f) { g.setColour (P.accent2.withAlpha (0.2f + 0.5f * v)); g.fillRect (x, yBase + 10.0f, 1.6f, 2.0f + 14.0f * std::sqrt (v)); }
    }
    g.restoreState();

    g.setFont (cinzel (10.0f).withExtraKerningFactor (0.15f));
    g.setColour (P.accent);
    juce::String label = view.recording ? juce::String ("RECORDING") : view.armed ? juce::String ("ARMED: PLAY SOMETHING")
        : view.playing ? (view.blow ? juce::String ("THE BLOW") : juce::String ("THE BUILD"))
        : view.hasSound ? juce::String ("READY") : juce::String ("ARM INPUT OR DROP A SOUND");
    g.drawText (label, juce::Rectangle<float> (c.x - 115.0f, c.y - 84.0f, 230.0f, 14.0f), juce::Justification::centred, false);
    g.setColour (P.dim);
    g.setFont (cinzel (9.0f).withExtraKerningFactor (0.2f));
    g.drawText (juce::String (length, 1) + " S  .  HUSH " + juce::String (juce::roundToInt (hush * 1000.0f)) + " MS", juce::Rectangle<float> (c.x - 100.0f, c.y - 66.0f, 200.0f, 12.0f), juce::Justification::centred, false);
    if (dropping)
    {
        g.setColour (P.ink);
        g.setFont (cinzel (13.0f).withExtraKerningFactor (0.2f));
        g.drawText ("DROP TO BUILD FROM IT", juce::Rectangle<float> (c.x - 150.0f, c.y - 8.0f, 300.0f, 20.0f), juce::Justification::centred, false);
    }
}

//==============================================================================
GallowsEditor::GallowsEditor (GallowsProcessor& p)
    : Editor (p, { "Gallows", kAbout, drawMark }), typed (p), stage (p), sound (p, Dsp::kMaxSeconds),
      set (p, "Gallows", [] (const sk::rite::TakeSet<GallowsProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<GallowsProcessor>::Out& out)
      {
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const int srcLen = juce::jmin ((int) s.meta[2], (int) s.audio.size());
          const int len = juce::jmax (1, (int) (srcLen / ratio));
          if (len < 256) return false;
          std::vector<float> src ((size_t) len);
          sk::resampleSinc (s.audio.data(), srcLen, ratio, src.data(), len);
          std::vector<float> prm (s.params.begin(), s.params.begin() + kNumParams);
          const char* const names[3] = { "full", "build only", "blow only (starts at the snap)" };
          std::vector<std::vector<float>> L (3), R (3);
          float pk = 1.0e-9f;
          for (int part = 0; part < 3; ++part)
          {
              if (! gal::renderTake (src.data(), len, s.rate, prm.data(), s.seed, part, L[(size_t) part], R[(size_t) part], &cancel)) return false;
              for (size_t i = 0; i < L[(size_t) part].size(); ++i)
                  pk = juce::jmax (pk, juce::jmax (std::abs (L[(size_t) part][i]), std::abs (R[(size_t) part][i])));
          }
          const float g = pk > 0.98f ? 0.98f / pk : 1.0f;   // one gain for all three, so the halves still add up to the whole
          for (int part = 0; part < 3; ++part)
          {
              for (auto& v : L[(size_t) part]) v *= g;
              for (auto& v : R[(size_t) part]) v *= g;
              out.labels.push_back (names[part]);
              out.L.push_back (std::move (L[(size_t) part])); out.R.push_back (std::move (R[(size_t) part]));
          }
          return true;
      })
{
    setStage (stage);

    node (pLength, "Length",    0.0f);
    node (pShape,  "Shape",    72.0f);
    node (pHush,   "Hush",    144.0f);
    node (pImpact, "Impact",  216.0f);
    node (pAfter,  "Aftermath", 288.0f);

    armButton = button ("ARM INPUT", [this] { typed.sendCommand (cmdArm); });
    armButton->setTooltip ("Arm, then play your sound once on the track: it is recorded and ready to build from. Click again to cancel.");
    playButton = button ("AUDITION", [this] { typed.sendCommand (cmdPlay); });
    playButton->setTooltip ("Hear the build and the blow on the track (again to stop).");
    snapButton = button ("SNAP", [this] { typed.sendCommand (cmdSnap); });
    snapButton->setTooltip ("While auditioning: jump straight to the blow.");

    chip.readyText = "DRAG THE TAKES";
    chip.busyText = "BUILDING...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag out the full take, the build only and the blow only. Right-click to save a copy.");
    setDragSet (chip);

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (sound.load (f, err)) { msg = "Loaded: " + f.getFileNameWithoutExtension(); typed.sendCommand (cmdPlay); }
        else msg = err;
        msgTicks = 30;
    };

    setting (pOpen, "Filter open");
    setting (pClosed, "Filter closed");
    setting (pSag, "Pitch sag");
    setting (pPulse, "Pulse rate");
    setting (pPulseDepth, "Pulse depth");
    setting (pSub, "Sub note");
    setting (pTone, "Aftermath tone");
    setting (pHitSrc, "Sound in blow");
    setting (pBuildLvl, "Build level");
    setting (pHitLvl, "Blow level");
    setting (pOutput, "Output");
    settingButton ("LOAD FILE", [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) { msg = e; msgTicks = 30; } }); });
    settingButton ("FORGET SOUND", [this] { sound.forget(); });
}

void GallowsEditor::tick()
{
    if (stage.haveView)
    {
        const auto& v = stage.view;
        const bool changed = sound.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures) sound.captured();
        lastCaptures = v.captures;
        set.poll (changed, sound.hasSound());
        armButton->setToggleState (v.armed || v.recording, juce::dontSendNotification);
        armButton->setButtonText (v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT"));
        playButton->setToggleState (v.playing, juce::dontSendNotification);
    }
    if (msgTicks > 0) --msgTicks;
}

void GallowsEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    const auto& v = stage.view;
    if (v.recording) { s = "Recording... (it stops when you stop playing)"; return; }
    if (v.armed) { s = "Armed: play your sound on the track"; return; }
    if (! sound.hasSound()) { s = "Press ARM INPUT and play something, or drop a sound on the disc"; return; }
    s = "Sound: " + sound.soundName() + "  (" + juce::String (sound.seconds(), 2) + " s)   .   " + (set.busy() ? "building the takes..." : "full, build and blow ready: drag them out");
}
