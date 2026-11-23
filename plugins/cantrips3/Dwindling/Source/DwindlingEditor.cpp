#include "DwindlingEditor.h"
#include <algorithm>
#include <cmath>

using namespace bro;

namespace
{
    const juce::Colour kGreen (0xff7fb07a), kAmber (0xffe0a53a), kRed (0xffd9503a);

    void dwindlingPalette()
    {
        skc::skin = 2;   // 1.2: the flask knob (organic), the rune slider, the lantern and the iron button, in this plugin's amber
        // the wide Hand's look, and the Rite palette for the drag chip
        skc::grimoireAccent() = { juce::Colour (0xffe0a53a), juce::Colour (0xffeee6c8), juce::Colour (0xff9fa385), juce::Colour (0xff0b0c0b) };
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

    juce::Colour healthColour (float sev)
    {
        return sev < 0.5f ? kGreen.interpolatedWith (kAmber, sev * 2.0f) : kAmber.interpolatedWith (kRed, (sev - 0.5f) * 2.0f);
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.1f); }

    using PV = std::function<float (int)>;

    class Caption : public juce::Component
    {
    public:
        explicit Caption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (skc::brass);
            g.setFont (captionFont());
            g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
        }
    private:
        juce::String text;
    };

    //==========================================================================
    // small pictures for the cards
    void artCourse (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const bro::Dsp::View*)
    {
        const int cs = juce::jlimit (0, 4, juce::roundToInt (pv (pCourse)));
        juce::Path p;
        for (int i = 0; i <= 60; ++i)
        {
            const float u = (float) i / 60.0f, s = (float) Dsp::course (cs, (double) u);
            const juce::Point<float> q (r.getX() + 8.0f + u * (r.getWidth() - 16.0f), r.getBottom() - 10.0f - s * (r.getHeight() - 20.0f));
            if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
        }
        g.setColour (skc::brass); g.strokePath (p, juce::PathStrokeType (1.8f));
    }

    void artDamage (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const bro::Dsp::View* v)
    {
        const float n = juce::jlimit (0.0f, 1.0f, pv (pNoise) * 0.01f), d = juce::jlimit (0.0f, 1.0f, pv (pDrop) * 0.01f);
        juce::Random rnd (99);
        const float x0 = r.getX() + 8.0f, w = r.getWidth() - 16.0f, mid = r.getCentreY();
        juce::Path p; p.startNewSubPath (x0, mid);
        for (int i = 1; i <= 60; ++i)
        {
            const float u = (float) i / 60.0f; const bool gone = rnd.nextFloat() < d * 0.25f;
            p.lineTo (x0 + u * w, mid + (gone ? 0.0f : (rnd.nextFloat() - 0.5f) * (4.0f + 30.0f * n)));
        }
        g.setColour (skc::brass.withAlpha (0.5f + (v != nullptr && v->dropping ? 0.4f : 0.0f))); g.strokePath (p, juce::PathStrokeType (1.4f));
    }

    void artEnd (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const bro::Dsp::View*)
    {
        const float mix = juce::jlimit (0.0f, 1.0f, pv (pMix) * 0.01f), flat = pv (pFlat) > 0.5f ? 1.0f : 0.0f;
        const float x0 = r.getX() + 12.0f, base = r.getBottom() - 10.0f, h = r.getHeight() - 22.0f;
        g.setColour (skc::brass.withAlpha (0.45f)); g.fillRect (x0, base - h * (1.0f - mix), 20.0f, h * (1.0f - mix));
        g.setColour (skc::brass); g.fillRect (x0 + 28.0f, base - h * mix, 20.0f, h * mix);
        if (flat > 0.5f) { g.setColour (kRed); g.drawLine (x0 + 60.0f, base - h * 0.5f, x0 + 96.0f, base - h * 0.5f, 2.0f); }
    }
}

juce::AudioProcessorEditor* DwindlingTraits::createEditor (sk::SkProcessorBase& p)
{
    dwindlingPalette();
    return sk::ui::makeEditor<DwindlingEditor> (static_cast<DwindlingProcessor&> (p));
}

//==============================================================================
DwindlingMap::DwindlingMap (DwindlingProcessor& p) : MapBase (p), typed (p) {}

void DwindlingMap::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

void DwindlingMap::tick()
{
    if (typed.copyView (view)) haveView = true;
    if (haveView)
    {
        needle += ((1.0f - view.severity) - needle) * 0.35f;
        phase += (1.0f / 30.0f) * (1.6f - 1.1f * juce::jlimit (0.0f, 1.0f, param (pSag) * 0.01f) * view.severity);   // the scope's trace runs slower as Sag takes hold
        if (lastDrops < 0) lastDrops = view.drops;
        if (view.drops != lastDrops) { lastDrops = view.drops; flick = 1.0f; }
        flick *= 0.82f;
    }
    repaint();
}

void DwindlingMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const float sev = haveView ? view.severity : 0.0f;
    const bool radio = param (pMode) < 0.5f;
    const auto text = skc::text, dim = skc::dim, brass = skc::brass;

    // the scope: the signal itself, drawn live. It gets smaller as the health falls, rougher with Noise, torn by Dropouts, slower with Sag,
    // and goes flat on a flatline. (1.3.0: it replaces the gauge)
    {
        const juce::Rectangle<float> r (324.0f, 12.0f, 330.0f, 138.0f);
        g.setColour (skc::mapBg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (brass.withAlpha (0.12f));
        for (int k = 1; k < 4; ++k) g.drawHorizontalLine (juce::roundToInt (r.getY() + r.getHeight() * (float) k / 4.0f), r.getX() + 2.0f, r.getRight() - 2.0f);
        for (int k = 1; k < 8; ++k) g.drawVerticalLine (juce::roundToInt (r.getX() + r.getWidth() * (float) k / 8.0f), r.getY() + 2.0f, r.getBottom() - 2.0f);
        g.setColour (brass.withAlpha (0.4f)); g.drawRoundedRectangle (r, 3.0f, 1.0f);

        const float health = 1.0f - sev;
        const float nz = juce::jlimit (0.0f, 1.0f, param (pNoise) * 0.01f) * (0.15f + 0.85f * sev);
        const float dr = juce::jlimit (0.0f, 1.0f, param (pDrop) * 0.01f) * sev;
        const bool dead = haveView && view.death > 0.0f;
        const float full = 0.44f * r.getHeight();
        float amp = full * health;
        if (dead) amp *= juce::jmax (0.0f, 1.0f - view.death);
        juce::Random rnd ((int) (juce::Time::getMillisecondCounter() / 33u));
        const float cy = r.getCentreY();
        juce::Path pth;
        constexpr int N = 150;
        for (int i = 0; i <= N; ++i)
        {
            const float u = (float) i / (float) N;
            float a = amp;
            if (dr > 0.02f && sev > 0.15f && std::sin ((float) i * 0.21f + phase * 3.0f) > 1.0f - dr * 1.4f) a *= 0.05f;   // a dropout
            const float s = std::sin (u * 16.3f - phase * 3.0f) * (0.7f + 0.3f * std::sin (u * 5.6f + phase));
            const float y = cy - a * s + (dead ? 0.0f : (rnd.nextFloat() - 0.5f) * r.getHeight() * 0.45f * nz);
            const juce::Point<float> q (r.getX() + 2.0f + u * (r.getWidth() - 4.0f), y);
            if (i == 0) pth.startNewSubPath (q); else pth.lineTo (q);
        }
        g.setColour (healthColour (sev).withAlpha (0.3f)); g.strokePath (pth, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (text); g.strokePath (pth, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (haveView && view.floorSev > 0.01f)
        {   // the scar: the most it can ever recover is marked on the left edge
            const float fy = full * (1.0f - view.floorSev);
            g.setColour (kRed);
            g.drawLine (r.getX() + 2.0f, cy - fy, r.getX() + 12.0f, cy - fy, 2.0f);
            g.drawLine (r.getX() + 2.0f, cy + fy, r.getX() + 12.0f, cy + fy, 2.0f);
        }
        g.setColour (text); g.setFont (skc::title (11.0f));
        g.drawText ((radio ? "RADIO " : "MACHINE ") + juce::String (juce::roundToInt (100.0f * health)) + " %", r.reduced (8.0f, 5.0f), juce::Justification::topRight, false);
        if (dead || (haveView && view.dropping))
        {
            g.setColour (kRed.withAlpha (0.95f));
            g.drawText (dead ? "FLATLINE" : (radio ? "PACKET LOST" : "MISFIRE"), r.reduced (8.0f, 5.0f), juce::Justification::topLeft, false);
        }
    }
    // the course
    {
        const juce::Rectangle<float> r (324.0f, 156.0f, 330.0f, 34.0f);
        g.setColour (skc::mapBg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (brass.withAlpha (0.45f)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
        const int cs = juce::jlimit (0, 4, juce::roundToInt (param (pCourse)));
        juce::Path pth;
        for (int i = 0; i <= 120; ++i)
        {
            const float u = (float) i / 120.0f, s = (float) Dsp::course (cs, (double) u);
            const juce::Point<float> q (r.getX() + 4.0f + u * (r.getWidth() - 8.0f), r.getBottom() - 6.0f - s * (r.getHeight() - 12.0f));
            if (i == 0) pth.startNewSubPath (q); else pth.lineTo (q);
        }
        g.setColour (dim.withAlpha (0.5f)); g.strokePath (pth, juce::PathStrokeType (1.2f));
        if (haveView && (view.running || view.ended))
        {
            const float u = view.run, s = (float) Dsp::course (cs, (double) u);
            const juce::Point<float> q (r.getX() + 4.0f + u * (r.getWidth() - 8.0f), r.getBottom() - 6.0f - s * (r.getHeight() - 12.0f));
            g.setColour (healthColour (s)); g.fillEllipse (q.x - 4.0f, q.y - 4.0f, 8.0f, 8.0f);
        }
        if (haveView && view.floorSev > 0.01f) { const float y = r.getBottom() - 6.0f - view.floorSev * (r.getHeight() - 12.0f); g.setColour (kRed.withAlpha (0.7f)); g.drawLine (r.getX() + 4.0f, y, r.getRight() - 4.0f, y, 1.0f); }
    }
    if (dropping)
    {
        g.setColour (brass.withAlpha (0.18f)); g.fillRect (getLocalBounds().toFloat().reduced (8.0f));
        g.setColour (brass); g.drawRect (getLocalBounds().toFloat().reduced (8.0f), 2.0f);
    }
    endClip (g);
}

//==============================================================================
DwindlingEditor::DwindlingEditor (DwindlingProcessor& p)
    : Editor (p, { "Dwind", "ling", "loses power",
                   "DWINDLING", "SIGNAL AND MACHINE", { "POWER" }, sk::ui::Emblem::bolt, 3, "BOOK III", 3, 3 }),
      typed (p), map (p), sound (p, Dsp::kMaxSeconds),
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
    setMap (map);
    setTightRows();

    // ---- the plate (860 x 212)
    auto list = [this] (int param, int cols, juce::Rectangle<int> r)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, param, cols);
        cg->setListStyle (true);
        plate (std::move (cg), r);
    };
    const int rowH = 24;
    plate (std::make_unique<Caption> ("MODE"),   { 16, 6, 120, 18 });    list (pMode,   1, { 12, 24, 140, rowH * 2 });
    plate (std::make_unique<Caption> ("DEVICE"), { 16, 78, 120, 18 });   list (pDevice, 1, { 12, 96, 140, rowH * 4 });
    plate (std::make_unique<Caption> ("COURSE"), { 166, 6, 120, 18 });   list (pCourse, 1, { 162, 24, 150, rowH * 5 });
    {
        auto b = std::make_unique<sk::ui::TextButton> ("RUN");
        b->setTooltip ("Starts the Course: health runs down by itself over Length.");
        b->onClick = [this] { typed.sendCommand (cmdRun); };
        plate (std::move (b), { 162, 150, 70, 26 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("REPAIR");
        b->setTooltip ("Lifts the damage that is not scarred.");
        b->onClick = [this] { typed.sendCommand (cmdRepair); };
        plate (std::move (b), { 238, 150, 74, 26 });
    }
    plate (std::make_unique<Caption> ("NOISE"), { 666, 6, 120, 18 });    list (pNoiseType, 2, { 662, 24, 186, rowH * 5 });
    {
        auto b = std::make_unique<sk::ui::TextButton> ("ARM INPUT");
        b->setTooltip ("Arm, then play a sound on the track: it is kept, and the chip below gives you it at steps of health, and the whole course. Click again to cancel.");
        b->onClick = [this] { typed.sendCommand (cmdArm); };
        armButton = plate (std::move (b), { 662, 150, 186, 26 });
    }
    {
        auto d = std::make_unique<sk::rite::DragSet>();
        d->readyText = "DRAG CLEAN TO DEAD";
        d->busyText = "RENDERING...";
        d->files = [this] { return set.files(); };
        d->busy = [this] { return sound.seconds() > 0.0f && set.busy(); };
        d->onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
        d->setTooltip ("Drag the files into your DAW or game project: the kept sound at steps of health from Clean to Dead (Stages), and the whole Course as one file when a Course is chosen. Mono files. Right-click to save a copy.");
        chip = plate (std::move (d), { 662, 180, 186, 26 });
    }
    map.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        msg = sound.load (f, err) ? "Bound: " + f.getFileNameWithoutExtension() : err;
        msgTicks = 30;
    };

    // ---- the three cards
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto art = [this, pv] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, pv, which] (juce::Graphics& g, juce::Rectangle<float> box)
        {
            const bro::Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
            if (which == 0) artCourse (g, box, pv, v);
            else if (which == 1) artDamage (g, box, pv, v);
            else artEnd (g, box, pv, v);
        });
    };

    wideCard (0, "I THE COURSE", "how far gone", art (0));
    dial (0, pHealth, "Health", 44);   // the flask: it empties as the health goes
    row (0, pLength, "Length");
    row (0, pScar, "Scar");
    row (0, pSeed, "Seed");

    wideCard (0, "II THE DAMAGE", "what it does", art (1));
    row (0, pNoise, "Noise");
    row (0, pDrop, "Dropouts");
    row (0, pGrit, "Grit");
    row (0, pSag, "Sag");
    row (0, pDull, "Dullness");

    wideCard (0, "III THE END", "and the level", art (2));
    toggle (0, pFlat, "Flatline");
    toggle (0, pRunOnPlay, "Run on play");
    row (0, pStages, "Stages");
    row (0, pMix, "Mix");
    row (0, pOutput, "Output");
    row (0, pCeiling, "Ceiling");

    finish();
}

void DwindlingEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("HEALTH");
    if (! map.hasView()) values.add ("100 %");
    else
    {
        const auto& v = map.currentView();
        values.add (juce::String (juce::roundToInt (100.0f * (1.0f - v.severity))) + " %" + (v.floorSev > 0.01f ? "   scar " + juce::String (juce::roundToInt (100.0f * v.floorSev)) + " %" : juce::String()));
    }
    labels.add ("SOUND");
    if (msgTicks > 0 && msg.isNotEmpty()) values.add (msg);
    else if (! sound.hasSound()) values.add (map.hasView() && map.currentView().recording ? "recording..." : (map.hasView() && map.currentView().armed ? "armed: play a sound" : "ARM INPUT or drop a sound for exports"));
    else values.add (sound.soundName() + " " + juce::String (sound.seconds(), 1) + " s, " + (set.busy() ? "rendering..." : "exports ready"));
    rightLabel = "COURSE";
    if (! map.hasView()) rightValue = "hold";
    else { const auto& v = map.currentView(); rightValue = v.running ? "running " + juce::String (juce::roundToInt (100.0f * v.run)) + " %" : (v.ended ? juce::String ("ended") : juce::String ("hold")); }
}

void DwindlingEditor::tick()
{
    if (map.hasView())
    {
        const auto& v = map.currentView();
        const bool changed = sound.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures) sound.captured();
        lastCaptures = v.captures;
        set.poll (changed, sound.hasSound());
        if (armButton != nullptr)
        {
            armButton->setToggleState (v.armed || v.recording, juce::dontSendNotification);
            armButton->setButtonText (v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT"));
        }
    }
    if (msgTicks > 0) --msgTicks;
}
