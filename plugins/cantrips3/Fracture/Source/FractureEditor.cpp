#include "FractureEditor.h"
#include <algorithm>
#include <cmath>

using namespace frc;
using sk::rite::kPi;

namespace
{
    const juce::Colour kGold (0xffb9a56b), kDust (0xffd9cdb0);

    void fracturePalette()
    {
        skc::skin = 1;   // 1.1: the rune ring dial (abstract), the rune slider, the lantern and the iron button, in this plugin's own colours
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff0d0b0a);
        P.panel = juce::Colour (0xff171310);
        P.line = juce::Colour (0xff4d4234);
        P.ink = juce::Colour (0xfff0e3c4);
        P.dim = juce::Colour (0xffa39a7c);
        P.accent = juce::Colour (0xffd9a05a);
        P.accent2 = juce::Colour (0xfff0e3c4);
        P.glow = juce::Colour (0xffe8b878);
    }

    // the little mark beside the title: a cracked square
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        g.drawRect (r.reduced (2.0f), 1.4f);
        juce::Path p;
        p.startNewSubPath (r.getX() + r.getWidth() * 0.55f, r.getY() + 2.0f);
        p.lineTo (r.getX() + r.getWidth() * 0.4f, r.getY() + r.getHeight() * 0.4f);
        p.lineTo (r.getX() + r.getWidth() * 0.62f, r.getY() + r.getHeight() * 0.6f);
        p.lineTo (r.getX() + r.getWidth() * 0.45f, r.getBottom() - 2.0f);
        g.strokePath (p, juce::PathStrokeType (1.4f));
    }

    juce::Colour materialColour (int m)
    {
        static const juce::uint32 c[7] = { 0xff8a6a3c, 0xffb9553b, 0xff7f8a94, 0xff8d8a80, 0xffa6d3e6, 0xffddd2b8, 0xff6a8cc4 };
        return juce::Colour (c[(size_t) juce::jlimit (0, 6, m)]);
    }

    // a cheap hash: the cracks of a cell are the same every time
    unsigned hashU (unsigned x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
    float unitF (unsigned x) { return (float) (hashU (x) >> 8) * (1.0f / 16777216.0f); }

    const char* const kAbout =
        "Fracture is an impact that remembers every hit. Put it on a hit sound (a crate, a door, a statue, a pot): it counts the hits it hears, and each one damages the object. The first hit sounds whole; the tenth sounds like something that has been beaten.\n\n"
        "The tile on the card is the object seen from the front, 5 by 5 cells. A hit lands on the cell at Strike X and Y (click the tile to choose; Scatter makes it wander) and cracks it and the cells round it (Radius). Wear is how much each hit does; a hard hit does more than a soft one. Damage is the same thing by hand: automate it, or drive it from Puppeteer, to tie the sound to a health value.\n\n"
        "What damage does: Holes (frequencies the object has lost), Detune (a sour copy of the sound beside the real one), Brittleness (duller, and the ring dies sooner), Rattle (a loose part buzzing), Debris (fragments of the hit's own tail scattered after it). The Material decides which frequencies are lost, how far it goes out of tune and what the fragments sound like. A hit that finishes the object off makes it Collapse: the body gives way and a burst of fragments falls. REPAIR (or starting the song, with Repair On Play) makes it whole.\n\n"
        "STRIKE plays your kept sound through it as if it came in on the track, so you can test it without playing anything. ARM INPUT keeps the next hit you play (or drop a file on the card); the chip below then gives you the stages: the same hit from Whole to Shatter, in the number of steps set by Stages (in the gear), as mono files.\n\n"
        "The sound is delayed by about 23 ms at any setting, and reported to the host. With Damage 0 and no hits the sound passes untouched.";
}

juce::AudioProcessorEditor* FractureTraits::createEditor (sk::SkProcessorBase& p)
{
    fracturePalette();
    return sk::rite::makeEditor<FractureEditor> (static_cast<FractureProcessor&> (p));
}

//==============================================================================
static constexpr float kCardW = 520.0f, kCardH = 420.0f;

FractureStage::FractureStage (FractureProcessor& p) : Stage (p), typed (p) {}

void FractureStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

void FractureStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    if (materialRect().contains (p)) { setParam (pMaterial, (float) ((juce::roundToInt (param (pMaterial)) + 1) % 7)); return; }
    if (collapseRect().contains (p)) { setParam (pCollapse, param (pCollapse) > 0.5f ? 0.0f : 1.0f); return; }
    if (strikeRect().contains (p)) { typed.sendCommand (cmdStrike); return; }
    if (repairRect().contains (p)) { typed.sendCommand (cmdRepair); return; }
    const auto t = tileRect();
    if (t.contains (p))
    {
        setParam (pPosX, juce::jlimit (0.0f, 100.0f, 100.0f * (p.x - t.getX()) / t.getWidth()));
        setParam (pPosY, juce::jlimit (0.0f, 100.0f, 100.0f * (p.y - t.getY()) / t.getHeight()));
    }
}

void FractureStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    if (! haveView) return;
    for (int i = 0; i < kCells; ++i) cellSm[(size_t) i] += (view.cell[(size_t) i] - cellSm[(size_t) i]) * 0.35f;
    if (lastHits < 0) lastHits = view.hits;
    if (view.hits != lastHits) { lastHits = view.hits; flash = 1.0f; }
    flash *= 0.88f;
    shatterSm += (view.shatter - shatterSm) * 0.4f;
}

void FractureStage::drawTile (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    const auto t = tileRect();
    const int mat = juce::jlimit (0, 6, juce::roundToInt (param (pMaterial)));
    const auto col = materialColour (mat);
    const float cw = t.getWidth() / (float) kGrid, ch = t.getHeight() / (float) kGrid;
    const unsigned seed = (unsigned) param (pSeed) * 131u + (unsigned) mat * 7u;
    const float fall = shatterSm;   // 0 whole .. 1 fallen
    for (int y = 0; y < kGrid; ++y)
        for (int x = 0; x < kGrid; ++x)
        {
            const int c = y * kGrid + x;
            const float d = juce::jlimit (0.0f, 1.0f, haveView ? cellSm[(size_t) c] : 0.0f);
            // a shard falls away from the middle when the object collapses
            const float h1 = unitF (seed + 17u * (unsigned) c), h2 = unitF (seed + 29u * (unsigned) c + 5u);
            const float dx = (h1 - 0.5f) * 30.0f * fall, dy = (14.0f + 90.0f * h2) * fall * fall;
            juce::Rectangle<float> r (t.getX() + (float) x * cw + dx, t.getY() + (float) y * ch + dy, cw, ch);
            const float alpha = (1.0f - 0.85f * fall);
            g.setColour (col.withMultipliedBrightness (1.0f - 0.55f * d).withAlpha (0.78f * alpha));
            g.fillRect (r.reduced (1.0f));
            g.setColour (col.brighter (0.4f).withAlpha (0.5f * alpha)); g.drawRect (r.reduced (1.0f), 0.8f);
            // the cracks: three, each longer as the cell is hurt
            g.setColour (juce::Colour (0xff0a0807).withAlpha (0.9f * alpha));
            for (int k = 0; k < 3; ++k)
            {
                const float len = juce::jlimit (0.0f, 1.0f, d * 1.5f - 0.3f * (float) k);
                if (len <= 0.0f) continue;
                const float a0 = unitF (seed + 101u * (unsigned) c + 13u * (unsigned) k) * 6.2831853f;
                juce::Path p;
                juce::Point<float> q (r.getCentreX() + (unitF (seed + 7u * (unsigned) c + (unsigned) k) - 0.5f) * cw * 0.3f, r.getCentreY() + (unitF (seed + 11u * (unsigned) c + (unsigned) k) - 0.5f) * ch * 0.3f);
                p.startNewSubPath (q);
                float a = a0;
                for (int s = 0; s < 5; ++s)
                {
                    if ((float) s / 5.0f > len) break;
                    a += (unitF (seed + 997u * (unsigned) c + 31u * (unsigned) (s + 5 * k)) - 0.5f) * 1.6f;
                    q.x += std::cos (a) * cw * 0.2f; q.y += std::sin (a) * ch * 0.2f;
                    p.lineTo (q);
                }
                g.strokePath (p, juce::PathStrokeType (1.1f + 1.3f * d));
            }
            if (d >= 0.999f) { g.setColour (juce::Colour (0xff0a0807).withAlpha (0.55f * alpha)); g.fillRect (r.reduced (1.0f)); }
        }
    // where hits land now, and the last one
    const float px = t.getX() + t.getWidth() * param (pPosX) * 0.01f, py = t.getY() + t.getHeight() * param (pPosY) * 0.01f;
    g.setColour (P.accent.withAlpha (0.8f)); g.drawLine (px - 7.0f, py, px + 7.0f, py, 1.2f); g.drawLine (px, py - 7.0f, px, py + 7.0f, 1.2f);
    if (haveView && view.strike >= 0)
    {
        const int sx = view.strike % kGrid, sy = view.strike / kGrid;
        const juce::Point<float> c (t.getX() + ((float) sx + 0.5f) * cw, t.getY() + ((float) sy + 0.5f) * ch);
        sk::rite::glow (g, c, 26.0f + 18.0f * flash, P.glow, 0.15f + 0.6f * flash);
        g.setColour (P.accent.withAlpha (0.4f + 0.6f * flash)); g.drawEllipse (c.x - 12.0f - 8.0f * (1.0f - flash), c.y - 12.0f - 8.0f * (1.0f - flash), 24.0f + 16.0f * (1.0f - flash), 24.0f + 16.0f * (1.0f - flash), 1.6f);
    }
}

void FractureStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    if (! built) { built = true; card = sk::card::makeCard ((int) kCardW, (int) kCardH, pal().bg, kGold); }
    const auto& P = pal();
    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));
    drawTile (g);

    auto pill = [&] (juce::Rectangle<float> r, const juce::String& text, bool on)
    {
        g.setColour (P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (on ? P.accent : kGold.withAlpha (0.55f)); g.drawRoundedRectangle (r, 3.0f, on ? 1.6f : 1.0f);
        g.setColour (on ? P.ink : P.dim); g.setFont (cinzel (8.5f).withExtraKerningFactor (0.1f));
        g.drawText (text.toUpperCase(), r, juce::Justification::centred, false);
    };
    pill (materialRect(), kMaterialNames[juce::jlimit (0, 6, juce::roundToInt (param (pMaterial)))], false);
    pill (collapseRect(), param (pCollapse) > 0.5f ? "Collapse: on" : "Collapse: off", param (pCollapse) > 0.5f);
    pill (strikeRect(), "Strike", false);
    pill (repairRect(), haveView && view.broken ? "Repair (broken)" : "Repair", haveView && view.broken);
    // the damage the sound shows now
    if (haveView)
    {
        g.setColour (P.line.withAlpha (0.8f)); g.fillRect (150.0f, 316.0f, 220.0f, 4.0f);
        g.setColour (P.accent.withAlpha (0.9f)); g.fillRect (150.0f, 316.0f, 220.0f * juce::jlimit (0.0f, 1.0f, view.damage), 4.0f);
    }
    if (dropping)
    {
        g.setColour (P.accent.withAlpha (0.18f)); g.fillRect (12.0f, 12.0f, kCardW - 24.0f, kCardH - 24.0f);
        g.setColour (P.accent); g.drawRect (12.0f, 12.0f, kCardW - 24.0f, kCardH - 24.0f, 2.0f);
    }
}

//==============================================================================
FractureEditor::FractureEditor (FractureProcessor& p)
    : Editor (p, { "Fracture", kAbout, drawMark }), typed (p), stage (p), sound (p, Dsp::kMaxSeconds),
      set (p, "Fracture", [] (const sk::rite::TakeSet<FractureProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<FractureProcessor>::Out& out)
      {
          // the sound, at the plugin's rate
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const int srcLen = juce::jmin ((int) s.meta[2], (int) s.audio.size());
          const int len = juce::jmax (1, (int) (srcLen / ratio));
          std::vector<float> rs ((size_t) len);
          sk::resampleSinc (s.audio.data(), srcLen, ratio, rs.data(), len);
          const int count = juce::jlimit (3, 8, juce::roundToInt (s.params[(size_t) pStages]));
          const bool collapse = s.params[(size_t) pCollapse] > 0.5f;
          // the same hit at each step of damage: Damage set, Wear 0 (no wear), so the sound is the object at that damage
          for (int k = 0; k < count; ++k)
          {
              auto q = s.params;
              q[(size_t) pWear] = 0.0f; q[(size_t) pAutoReset] = 0.0f; q[(size_t) pMix] = 100.0f;
              q[(size_t) pDamage] = 100.0f * (float) k / (float) (count - 1);
              auto d = std::make_unique<Dsp>();
              d->prepare (s.rate);
              d->setParams (q.data());
              const int lat = d->getLatencySamples();
              const int N = len + lat + (int) (3.5 * s.rate);
              std::vector<float> v; v.reserve ((size_t) (len + (int) (s.rate * 3)));
              double o[8]; int quiet = 0;
              for (int i = 0; i < N; ++i)
              {
                  if ((i & 1023) == 0 && cancel.load()) return false;
                  const double x = i < len ? (double) rs[(size_t) i] : 0.0;
                  d->process (x, x, o);
                  if (i < lat) continue;
                  v.push_back ((float) o[0]);
                  if (i >= len + lat) { quiet = std::abs (o[0]) < 1.0e-5 ? quiet + 1 : 0; if (quiet > (int) (0.3 * s.rate)) break; }
              }
              size_t end = v.size(); while (end > 1 && std::abs (v[end - 1]) < 1.0e-4f) --end;
              end = juce::jmin (v.size(), end + (size_t) (0.02 * s.rate));
              v.resize (end);
              const size_t fade = juce::jmin (end, (size_t) (0.01 * s.rate));
              for (size_t i = 0; i < fade; ++i) v[end - 1 - i] *= (float) i / (float) fade;
              out.labels.push_back (k == 0 ? juce::String ("Whole") : (k == count - 1 ? juce::String (collapse ? "Shatter" : "Ruined") : "Damage " + juce::String (juce::roundToInt (100.0f * (float) k / (float) (count - 1)))));
              out.L.push_back (std::move (v));
          }
          return true;
      })
{
    setStage (stage);

    // nine dials round the tile: Wear, Radius, Scatter | Holes, Detune, Brittleness | Rattle, Debris, Damage
    auto place = [this] (int param, const char* label, float cx, float cy) { auto* n = node (param, label, 0.0f); n->setBounds ((int) (20.0f + cx - 42.0f), (int) (70.0f + cy - 42.0f), 84, 84); };   // stage coordinates (the stage starts at 20, 70)
    place (pWear,    "Wear",         74.0f, 108.0f);
    place (pRadius,  "Radius",       74.0f, 196.0f);
    place (pScatter, "Scatter",      74.0f, 284.0f);
    place (pHoles,   "Holes",       446.0f, 108.0f);
    place (pDetune,  "Detune",      446.0f, 196.0f);
    place (pBrittle, "Brittleness", 446.0f, 284.0f);
    place (pRattle,  "Rattle",      168.0f, 366.0f);
    place (pDebris,  "Debris",      260.0f, 366.0f);
    place (pDamage,  "Damage",      352.0f, 366.0f);

    armButton = button ("ARM INPUT", [this] { typed.sendCommand (cmdArm); });
    armButton->setTooltip ("Arm, then play a hit on the track: it is recorded as your sound, and the chip below gives you its stages. Click again to cancel.");

    chip.readyText = "DRAG THE STAGES";
    chip.busyText = "RENDERING STAGES...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return sound.seconds() > 0.0f && set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag the files into your DAW or game project: the same hit from Whole to Shatter, one file per step of damage (Stages, in the gear). Mono files. Right-click to save a copy.");
    setDragSet (chip);

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        msg = sound.load (f, err) ? "Bound: " + f.getFileNameWithoutExtension() : err;
        msgTicks = 30;
    };

    setting (pSens, "Sensitivity");
    setting (pAutoReset, "Repair on play");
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

void FractureEditor::footer (juce::String& left, juce::String& right)
{
    if (! stage.haveView) { left = "HITS"; right = "DAMAGE"; return; }
    const auto& v = stage.view;
    left = "HITS " + juce::String (v.hits) + (v.broken ? "   BROKEN" : juce::String());
    right = "DAMAGE " + juce::String (juce::roundToInt (100.0f * v.damage)) + " %";
}

void FractureEditor::tick()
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

void FractureEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    if (! sound.hasSound()) { s = stage.view.recording ? juce::String ("recording...") : (stage.view.armed ? juce::String ("armed: play a hit on the track") : juce::String ("ARM INPUT or drop a hit on the card for the stages and STRIKE")); return; }
    s = sound.soundName() + " " + juce::String (sound.seconds(), 1) + " s, " + (set.busy() ? "rendering stages..." : "stages ready");
}
