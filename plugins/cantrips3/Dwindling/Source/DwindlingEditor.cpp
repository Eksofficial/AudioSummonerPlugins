#include "DwindlingEditor.h"
#include <algorithm>
#include <cmath>

using namespace bro;

namespace
{
    const juce::Colour kGold (0xffb9a56b), kGreen (0xff7fb07a), kAmber (0xffe0a53a), kRed (0xffd9503a);

    void dwindlingPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff0b0c0b);
        P.panel = juce::Colour (0xff141614);
        P.line = juce::Colour (0xff434a3c);
        P.ink = juce::Colour (0xffeee6c8);
        P.dim = juce::Colour (0xff9fa385);
        P.accent = juce::Colour (0xffe0a53a);
        P.accent2 = juce::Colour (0xffeee6c8);
        P.glow = juce::Colour (0xffe8c070);
    }

    // the little mark beside the title: a battery
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        g.drawRect (r.getX() + 1.0f, r.getY() + 4.0f, r.getWidth() - 5.0f, r.getHeight() - 8.0f, 1.4f);
        g.fillRect (r.getRight() - 4.0f, r.getCentreY() - 2.5f, 3.0f, 5.0f);
        g.fillRect (r.getX() + 3.0f, r.getY() + 6.0f, (r.getWidth() - 9.0f) * 0.35f, r.getHeight() - 12.0f);
    }

    juce::Colour healthColour (float sev)
    {
        return sev < 0.5f ? kGreen.interpolatedWith (kAmber, sev * 2.0f) : kAmber.interpolatedWith (kRed, (sev - 0.5f) * 2.0f);
    }

    const char* const kAbout =
        "Dwindling is a signal or a machine losing power. In Radio mode a voice goes through a comms device (Handheld, Helmet, Field Phone, Ship Comms) that loses its signal: the band closes in, static and crackle rise, packets are lost (silence, a repeated scrap, a scramble), the sample rate and bit depth fall and the battery sags, so the voice droops in pitch. In Machine mode an engine, generator or reactor wears out: it loses speed, rattles, misfires (it stutters and dips), crackles electrically with a flickering hum and loses its highs. At the very end it spins down and goes silent (Flatline).\n\n"
        "Health is how well it is (100 healthy, 0 dead; a healthy Machine passes the sound untouched). Set it by hand, automate it, or drive it from Puppeteer to tie it to a health value in your game. A Course runs health down by itself over Length when you press RUN: Steady Fade, Slow Then Sudden, Intermittent (it fails, recovers, fails again and dies) or Sudden Death. The curve on the card shows it, with a dot walking along it.\n\n"
        "Scar (in the gear) keeps damage: the worst it got stays as a floor of that share, so a reactor that melted stays ruined while an engine that only coughed recovers fully. REPAIR lifts what is not scarred.\n\n"
        "ARM INPUT keeps the next sound you play on the track (or drop a file on the card). The chip below then gives you that sound at steps of health, from Clean to Dead (Stages, in the gear), and the whole Course as one file.\n\n"
        "The sound is delayed by about 23 ms at any setting, and reported to the host.";
}

juce::AudioProcessorEditor* DwindlingTraits::createEditor (sk::SkProcessorBase& p)
{
    dwindlingPalette();
    return sk::rite::makeEditor<DwindlingEditor> (static_cast<DwindlingProcessor&> (p));
}

//==============================================================================
static constexpr float kCardW = 520.0f, kCardH = 420.0f;

DwindlingStage::DwindlingStage (DwindlingProcessor& p) : Stage (p), typed (p) {}

void DwindlingStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

void DwindlingStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    if (modeRect().contains (p)) { setParam (pMode, param (pMode) > 0.5f ? 0.0f : 1.0f); return; }
    if (deviceRect().contains (p) && param (pMode) < 0.5f) { setParam (pDevice, (float) ((juce::roundToInt (param (pDevice)) + 1) % 4)); return; }
    if (courseRect().contains (p)) { setParam (pCourse, (float) ((juce::roundToInt (param (pCourse)) + 1) % 5)); return; }
    if (runRect().contains (p)) { typed.sendCommand (cmdRun); return; }
    if (repairRect().contains (p)) { typed.sendCommand (cmdRepair); return; }
}

void DwindlingStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    if (! haveView) return;
    needle += ((1.0f - view.severity) - needle) * 0.35f;
    if (lastDrops < 0) lastDrops = view.drops;
    if (view.drops != lastDrops) { lastDrops = view.drops; flick = 1.0f; }
    flick *= 0.82f;
}

void DwindlingStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    if (! built) { built = true; card = sk::card::makeCard ((int) kCardW, (int) kCardH, pal().bg, kGold); }
    const auto& P = pal();
    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));
    const float sev = haveView ? view.severity : 0.0f;

    auto pill = [&] (juce::Rectangle<float> r, const juce::String& text, bool on)
    {
        g.setColour (P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (on ? P.accent : kGold.withAlpha (0.55f)); g.drawRoundedRectangle (r, 3.0f, on ? 1.6f : 1.0f);
        g.setColour (on ? P.ink : P.dim); g.setFont (cinzel (8.5f).withExtraKerningFactor (0.1f));
        g.drawText (text.toUpperCase(), r, juce::Justification::centred, false);
    };
    const bool radio = param (pMode) < 0.5f;
    pill (modeRect(), kModeNames[radio ? 0 : 1], false);
    pill (deviceRect(), radio ? juce::String (kDeviceNames[juce::jlimit (0, 3, juce::roundToInt (param (pDevice)))]) : juce::String ("-"), false);
    pill (courseRect(), kCourseNames[juce::jlimit (0, 4, juce::roundToInt (param (pCourse)))], param (pCourse) > 0.5f);
    pill (runRect(), "Run", haveView && view.running);
    pill (repairRect(), "Repair", false);

    // the gauge: an arc from 210 to -30 degrees, coloured by health, and a needle
    {
        const juce::Point<float> c (260.0f, 150.0f); const float R = 78.0f;
        for (int i = 0; i < 24; ++i)
        {
            const float a0 = juce::degreesToRadians (210.0f - 240.0f * (float) i / 24.0f), a1 = juce::degreesToRadians (210.0f - 240.0f * (float) (i + 1) / 24.0f - 1.2f);
            const float hSev = 1.0f - (float) i / 24.0f;   // left is healthy
            juce::Path seg; seg.addCentredArc (c.x, c.y, R, R, 0.0f, 1.5707963f - a0, 1.5707963f - a1, true);
            const bool lit = (float) i / 24.0f <= (1.0f - sev) + 0.02f;
            g.setColour (healthColour (1.0f - hSev).withAlpha (lit ? 0.95f : 0.22f)); g.strokePath (seg, juce::PathStrokeType (7.0f));
        }
        const float ang = juce::degreesToRadians (210.0f - 240.0f * (1.0f - juce::jlimit (0.0f, 1.0f, needle)));
        const float jitter = flick * std::sin (juce::Time::getMillisecondCounterHiRes() * 0.08f) * 0.12f;
        const juce::Point<float> tip (c.x + std::cos (ang + jitter) * (R - 10.0f), c.y - std::sin (ang + jitter) * (R - 10.0f));
        g.setColour (P.bg); g.drawLine (c.x, c.y, tip.x, tip.y, 5.0f);
        g.setColour (healthColour (sev)); g.drawLine (c.x, c.y, tip.x, tip.y, 2.6f);
        g.setColour (P.ink); g.fillEllipse (c.x - 5.0f, c.y - 5.0f, 10.0f, 10.0f);
        if (haveView && view.floorSev > 0.01f)
        {   // the scar: a mark on the rim where it cannot go back past
            const float fa = juce::degreesToRadians (210.0f - 240.0f * (1.0f - view.floorSev));
            g.setColour (kRed); g.drawLine (c.x + std::cos (fa) * (R + 6.0f), c.y - std::sin (fa) * (R + 6.0f), c.x + std::cos (fa) * (R + 14.0f), c.y - std::sin (fa) * (R + 14.0f), 2.4f);
        }
        g.setColour (P.ink); g.setFont (cinzel (15.0f).withExtraKerningFactor (0.1f));
        g.drawText (juce::String (juce::roundToInt (100.0f * (1.0f - sev))) + " %", juce::Rectangle<float> (c.x - 50.0f, c.y + 14.0f, 100.0f, 20.0f), juce::Justification::centred, false);
        g.setColour (P.dim); g.setFont (cinzel (8.0f).withExtraKerningFactor (0.2f));
        g.drawText (haveView && view.death > 0.0f ? "FLATLINE" : (radio ? "SIGNAL" : "HEALTH"), juce::Rectangle<float> (c.x - 50.0f, c.y + 34.0f, 100.0f, 12.0f), juce::Justification::centred, false);
        if (haveView && view.dropping) { g.setColour (kRed.withAlpha (0.9f)); g.drawText (radio ? "PACKET LOST" : "MISFIRE", juce::Rectangle<float> (c.x - 60.0f, c.y - R - 24.0f, 120.0f, 12.0f), juce::Justification::centred, false); }
    }
    // the course
    {
        const auto r = graphRect();
        g.setColour (P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (kGold.withAlpha (0.45f)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
        const int cs = juce::jlimit (0, 4, juce::roundToInt (param (pCourse)));
        juce::Path pth;
        for (int i = 0; i <= 120; ++i)
        {
            const float u = (float) i / 120.0f, s = (float) Dsp::course (cs, (double) u);
            const juce::Point<float> q (r.getX() + 4.0f + u * (r.getWidth() - 8.0f), r.getBottom() - 6.0f - s * (r.getHeight() - 12.0f));
            if (i == 0) pth.startNewSubPath (q); else pth.lineTo (q);
        }
        g.setColour (P.dim.withAlpha (0.5f)); g.strokePath (pth, juce::PathStrokeType (1.2f));
        if (haveView && (view.running || view.ended))
        {
            const float u = view.run, s = (float) Dsp::course (cs, (double) u);
            const juce::Point<float> q (r.getX() + 4.0f + u * (r.getWidth() - 8.0f), r.getBottom() - 6.0f - s * (r.getHeight() - 12.0f));
            g.setColour (healthColour (s)); g.fillEllipse (q.x - 4.0f, q.y - 4.0f, 8.0f, 8.0f);
            g.setColour (healthColour (s).withAlpha (0.3f)); g.drawLine (q.x, q.y, q.x, r.getBottom() - 4.0f, 1.0f);
        }
        if (haveView && view.floorSev > 0.01f) { const float y = r.getBottom() - 6.0f - view.floorSev * (r.getHeight() - 12.0f); g.setColour (kRed.withAlpha (0.7f)); g.drawLine (r.getX() + 4.0f, y, r.getRight() - 4.0f, y, 1.0f); }
    }
    if (dropping)
    {
        g.setColour (P.accent.withAlpha (0.18f)); g.fillRect (12.0f, 12.0f, kCardW - 24.0f, kCardH - 24.0f);
        g.setColour (P.accent); g.drawRect (12.0f, 12.0f, kCardW - 24.0f, kCardH - 24.0f, 2.0f);
    }
}

//==============================================================================
DwindlingEditor::DwindlingEditor (DwindlingProcessor& p)
    : Editor (p, { "Dwindling", kAbout, drawMark }), typed (p), stage (p), sound (p, Dsp::kMaxSeconds),
      set (p, "Dwindling", [] (const sk::rite::TakeSet<DwindlingProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<DwindlingProcessor>::Out& out)
      {
          // the sound, at the plugin's rate
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const int srcLen = juce::jmin ((int) s.meta[2], (int) s.audio.size());
          const int len = juce::jmax (1, (int) (srcLen / ratio));
          std::vector<float> rs ((size_t) len);
          sk::resampleSinc (s.audio.data(), srcLen, ratio, rs.data(), len);
          auto render = [&] (std::vector<float> q, bool course, double seconds, juce::String label) -> bool
          {
              auto d = std::make_unique<Dsp>();
              d->prepare (s.rate);
              d->setParams (q.data());
              if (course) d->command (cmdRun);
              const int lat = d->getLatencySamples();
              const int N = (int) (seconds * s.rate) + lat;
              std::vector<float> v; v.reserve ((size_t) N); double o[8];
              for (int i = 0; i < N; ++i)
              {
                  if ((i & 1023) == 0 && cancel.load()) return false;
                  const double x = course ? (double) rs[(size_t) (i % len)] : (i < len ? (double) rs[(size_t) i] : 0.0);
                  d->process (x, x, o);
                  if (i >= lat) v.push_back ((float) o[0]);
              }
              size_t end = v.size(); while (end > 1 && std::abs (v[end - 1]) < 1.0e-4f) --end;
              end = juce::jmin (v.size(), end + (size_t) (0.05 * s.rate)); v.resize (end);
              const size_t fade = juce::jmin (end, (size_t) (0.01 * s.rate));
              for (size_t i = 0; i < fade; ++i) v[end - 1 - i] *= (float) i / (float) fade;
              out.labels.push_back (label); out.L.push_back (std::move (v));
              return true;
          };
          const int count = juce::jlimit (3, 8, juce::roundToInt (s.params[(size_t) pStages]));
          for (int k = 0; k < count; ++k)
          {
              auto q = s.params; q[(size_t) pCourse] = 0.0f; q[(size_t) pRunOnPlay] = 0.0f; q[(size_t) pScar] = 0.0f;
              const float h = 100.0f * (1.0f - (float) k / (float) (count - 1));
              q[(size_t) pHealth] = h;
              if (! render (q, false, (double) len / s.rate + 3.5, k == 0 ? "Clean" : (k == count - 1 ? "Dead" : "Health " + juce::String (juce::roundToInt (h))))) return false;
          }
          if (s.params[(size_t) pCourse] > 0.5f)
          {
              auto q = s.params; q[(size_t) pHealth] = 100.0f; q[(size_t) pRunOnPlay] = 0.0f;
              if (! render (q, true, (double) s.params[(size_t) pLength] + 3.0, "Course")) return false;
          }
          return true;
      })
{
    setStage (stage);

    auto place = [this] (int param, const char* label, float cx, float cy) { auto* n = node (param, label, 0.0f); n->setBounds ((int) (20.0f + cx - 39.0f), (int) (70.0f + cy - 39.0f), 78, 78); };
    place (pHealth, "Health",    62.0f, 368.0f);
    place (pNoise,  "Noise",    141.0f, 368.0f);
    place (pDrop,   "Dropouts", 220.0f, 368.0f);
    place (pGrit,   "Grit",     299.0f, 368.0f);
    place (pSag,    "Sag",      378.0f, 368.0f);
    place (pDull,   "Dullness", 457.0f, 368.0f);

    armButton = button ("ARM INPUT", [this] { typed.sendCommand (cmdArm); });
    armButton->setTooltip ("Arm, then play a sound on the track: it is kept, and the chip below gives you it at steps of health, and the whole course. Click again to cancel.");

    chip.readyText = "DRAG CLEAN TO DEAD";
    chip.busyText = "RENDERING...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return sound.seconds() > 0.0f && set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag the files into your DAW or game project: the kept sound at steps of health from Clean to Dead (Stages, in the gear), and the whole Course as one file when a Course is chosen. Mono files. Right-click to save a copy.");
    setDragSet (chip);

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        msg = sound.load (f, err) ? "Bound: " + f.getFileNameWithoutExtension() : err;
        msgTicks = 30;
    };

    setting (pScar, "Scar");
    setting (pLength, "Length");
    setting (pFlat, "Flatline");
    setting (pRunOnPlay, "Run on play");
    setting (pSeed, "Seed");
    setting (pStages, "Stages");
    setting (pMix, "Mix");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    settingsPage();
    outputSettings();
    settingButton ("LOAD FILE", [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) { msg = e; msgTicks = 30; } }); });
    settingButton ("FORGET SOUND", [this] { sound.forget(); });
}

void DwindlingEditor::footer (juce::String& left, juce::String& right)
{
    if (! stage.haveView) { left = "HEALTH"; right = "COURSE"; return; }
    const auto& v = stage.view;
    left = "HEALTH " + juce::String (juce::roundToInt (100.0f * (1.0f - v.severity))) + " %" + (v.floorSev > 0.01f ? "   SCAR " + juce::String (juce::roundToInt (100.0f * v.floorSev)) + " %" : juce::String());
    right = v.running ? "RUNNING " + juce::String (juce::roundToInt (100.0f * v.run)) + " %" : (v.ended ? juce::String ("ENDED") : juce::String ("HOLD"));
}

void DwindlingEditor::tick()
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
    }
    if (msgTicks > 0) --msgTicks;
}

void DwindlingEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    if (! sound.hasSound()) { s = stage.view.recording ? juce::String ("recording...") : (stage.view.armed ? juce::String ("armed: play a sound on the track") : juce::String ("ARM INPUT or drop a sound on the card for the exports")); return; }
    s = sound.soundName() + " " + juce::String (sound.seconds(), 1) + " s, " + (set.busy() ? "rendering..." : "exports ready");
}
