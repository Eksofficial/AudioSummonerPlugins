#include "ForgeFireEditor.h"
#include <algorithm>
#include <cmath>

using namespace ffr;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    const juce::Colour kGold (0xffb9a56b), kEmber (0xffe07a3a), kHot (0xfff6c27a);

    void forgePalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff0b0b09);
        P.panel = juce::Colour (0xff15160f);
        P.line = juce::Colour (0xff4b4730);
        P.ink = juce::Colour (0xfff0e3c4);
        P.dim = juce::Colour (0xffa39a7c);
        P.accent = juce::Colour (0xff77ad88);
        P.accent2 = juce::Colour (0xfff0e3c4);
        P.glow = juce::Colour (0xff8fd0a4);
    }

    // the little mark beside the title: an anvil
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        juce::Path p;
        const float x0 = r.getX(), x1 = r.getRight(), y0 = r.getY() + 2.0f, y1 = r.getBottom() - 1.0f, cx = r.getCentreX();
        p.startNewSubPath (x0, y0 + 2.0f); p.lineTo (x0 + 5.0f, y0); p.lineTo (x1, y0); p.lineTo (x1, y0 + 4.0f);
        p.lineTo (cx + 4.0f, y0 + 4.0f); p.lineTo (cx + 3.0f, y1 - 5.0f); p.lineTo (cx + 7.0f, y1 - 5.0f); p.lineTo (cx + 7.0f, y1);
        p.lineTo (cx - 7.0f, y1); p.lineTo (cx - 7.0f, y1 - 5.0f); p.lineTo (cx - 3.0f, y1 - 5.0f); p.lineTo (cx - 4.0f, y0 + 4.0f);
        p.lineTo (x0 + 6.0f, y0 + 4.0f); p.closeSubPath();
        g.strokePath (p, juce::PathStrokeType (1.4f));
    }

    const char* const kAbout =
        "Forge-fire takes a sound apart two ways and puts an effect on every part.\n\n"
        "The hit: a hit is split into Attack (its first few milliseconds), Pump (its body, as it settles) and Sustain (everything steady, and what is left). Sense is how readily a sound counts as a hit; Attack Length and Pump Length (in the gear) set where one part ends and the next begins. "
        "The three always add back to the original, so with no effects they are a transient shaper: each part's Level moves it.\n\n"
        "The bands: the result is then split into Low, Mid and High (the crossovers are in the gear), each with its own effect and Level. While every band Level is 0 dB the sound itself is never filtered: only what the effects add is mixed in, so hits keep their punch. Wet (in the gear) is a parallel dry path for the whole plugin.\n\n"
        "Pick a part with the tabs along the bottom. The dials on the ring are that part's: Effect, Mix (how much of the effect the part gets: 100 % is the calibrated, gentle amount; the metal adds its ring to the part and can go to 300 %), Level, then three knobs and a Type that mean what the effect says:\n"
        "  Modal Bank: Tune, Ring, Bright, Material (Anvil, Blade, Bell, Plate, Pipe, Coins). Hits ring like struck metal.\n"
        "  Saturate: Drive, Tone, Edge, Flavor (Ember, Slag, Cinder, Quench, Rust, Hammerhead, Molten). Seven different kinds of distortion, 2x oversampled, nothing noisy added.\n"
        "  Squash: Squash, Attack, Release, Mode (Brickwall, Pump, Upward, Crush). An over-the-top compressor; Pump ducks everything under the bass, Upward lifts what is quiet.\n"
        "  Pitch Drop: Depth, Time, Wobble, Curve (Drop, Dive, Snap, Tumble). The pitch falls on every hit.\n"
        "Attack and Pump are fed short hits, so a metal rings about as loud as the hit. Sustain and the bands are fed steady sound, so their metal is level-matched to it; raise Level if you want more.\n\n"
        "Stems: ARM INPUT and play something on the track (or drop a file on the card), and the sound is kept. The chip at the bottom then holds three mono files to drag into your DAW: with STEMS: BANDS (click it on the card or in the gear) the Low, Mid and High (the whole chain, so they add up to the plugin's sound), with STEMS: LAYERS the Attack, Pump and Sustain of the hit (after their effects, before the bands). They follow every setting.\n\n"
        "On the card: the anvil throws sparks on every hit, the Attack, Pump and Sustain tabs light with how much of the sound is in each part right now, and the anvil glows while an effect works.";
}

juce::AudioProcessorEditor* ForgeFireTraits::createEditor (sk::SkProcessorBase& p)
{
    forgePalette();
    return sk::rite::makeEditor<ForgeFireEditor> (static_cast<ForgeFireProcessor&> (p));
}

//==============================================================================
static constexpr float kArtX = 175.0f, kArtY = 76.0f;   // the anvil on the card (stage coordinates)
static constexpr float kCardW = 520.0f, kCardH = 420.0f;

ForgeFireStage::ForgeFireStage (ForgeFireProcessor& p) : Stage (p), typed (p) {}

juce::Rectangle<float> ForgeFireStage::tabRect (int i) const
{
    const float w = 56.0f, gap = 6.0f, gapMid = 14.0f, total = 6 * w + 4 * gap + gapMid;
    const float x0 = (kCardW - total) * 0.5f;
    const float x = x0 + (float) i * (w + gap) + (i >= 3 ? gapMid - gap : 0.0f);
    return { x, 380.0f, w, 26.0f };
}

void ForgeFireStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

void ForgeFireStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    if (stemsRect().contains (p)) { setParam (pStems, param (pStems) < 0.5f ? 1.0f : 0.0f); return; }
    for (int i = 0; i < kSlots; ++i)
        if (tabRect (i).contains (p)) { sel = i; return; }
}

void ForgeFireStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (slotParam (sel, fMix), param (slotParam (sel, fMix)) + w.deltaY * 40.0f);
}

void ForgeFireStage::update (float dt)
{
    if (typed.copyView (view)) haveView = true;
    if (! haveView) return;
    for (int i = 0; i < kSlots; ++i) slotSm[(size_t) i] += (view.slot[(size_t) i] - slotSm[(size_t) i]) * 0.3f;
    for (int i = 0; i < 3; ++i) layerSm[(size_t) i] += (view.layer[(size_t) i] - layerSm[(size_t) i]) * 0.5f;
    float ring = 0.0f; for (float v : slotSm) ring = std::max (ring, v);
    heat += (ring - heat) * 0.15f;

    // a hit throws sparks off the face
    if (lastHits < 0) lastHits = view.hits;
    if (view.hits != lastHits)
    {
        lastHits = view.hits;
        const int n = 6 + (int) (20.0f * view.hitStrength);
        for (int i = 0; i < n; ++i)
        {
            auto& s = sparks[(size_t) nextSpark]; nextSpark = (nextSpark + 1) % (int) sparks.size();
            const float a = (rnd() - 0.5f) * 2.6f, sp = 50.0f + 150.0f * rnd() * (0.4f + view.hitStrength);
            s.x = kArtX + art::faceX + (rnd() - 0.5f) * 40.0f; s.y = kArtY + art::faceY - 2.0f;
            s.vx = std::sin (a) * sp; s.vy = -std::cos (a) * sp * 0.9f;
            s.max = s.life = 0.35f + 0.7f * rnd();
        }
    }
    for (auto& s : sparks)
        if (s.life > 0.0f) { s.life -= dt; s.x += s.vx * dt; s.y += s.vy * dt; s.vy += 320.0f * dt; s.vx *= 0.99f; }
}

void ForgeFireStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    if (! built)
    {
        built = true;
        card = sk::card::makeCard ((int) kCardW, (int) kCardH, pal().bg, kGold);
        anvil = sk::card::stipple ((int) art::W, (int) art::H, art::makeDots());
    }
    const auto& P = pal();
    const juce::Point<float> face (kArtX + art::faceX, kArtY + art::faceY + 8.0f);

    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));

    // a cool green breath behind the anvil, and hot iron where metal is ringing
    glow (g, { face.x, face.y + 60.0f }, 150.0f, P.glow, 0.05f + 0.06f * (float) (haveView ? view.level : 0.0f));
    if (heat > 0.01f) glow (g, face, 110.0f, kEmber, 0.10f + 0.5f * heat);

    g.drawImageTransformed (anvil, juce::AffineTransform::scale (0.5f).translated (kArtX, kArtY));
    if (heat > 0.01f) glow (g, { face.x, face.y - 2.0f }, 60.0f, kHot, 0.25f * heat);

    // sparks
    for (const auto& s : sparks)
    {
        if (s.life <= 0.0f) continue;
        const float u = s.life / s.max;
        g.setColour (kHot.interpolatedWith (kEmber, 1.0f - u).withAlpha (std::min (1.0f, u * 1.6f)));
        g.drawLine (s.x, s.y, s.x - s.vx * 0.03f, s.y - s.vy * 0.03f, 1.3f);
    }

    // the six tabs
    g.setFont (cinzel (9.0f).withExtraKerningFactor (0.08f));
    for (int i = 0; i < kSlots; ++i)
    {
        const auto r = tabRect (i);
        const bool on = i == sel;
        const bool fxOn = typed.getParam (slotParam (i, fFx)) > 0.5f && typed.getParam (slotParam (i, fMix)) > 0.0f;
        const float lw = i < 3 ? layerSm[(size_t) i] : 0.0f;
        juce::Path c;
        const float k = 4.0f;
        c.startNewSubPath (r.getX() + k, r.getY()); c.lineTo (r.getRight() - k, r.getY()); c.lineTo (r.getRight(), r.getY() + k); c.lineTo (r.getRight(), r.getBottom() - k);
        c.lineTo (r.getRight() - k, r.getBottom()); c.lineTo (r.getX() + k, r.getBottom()); c.lineTo (r.getX(), r.getBottom() - k); c.lineTo (r.getX(), r.getY() + k); c.closeSubPath();
        g.setColour (P.bg.withAlpha (0.92f)); g.fillPath (c);
        g.setColour (P.accent.withAlpha (0.10f + 0.45f * lw)); g.fillPath (c);
        g.setColour (on ? P.accent : kGold.withAlpha (0.55f));
        g.strokePath (c, juce::PathStrokeType (on ? 1.6f : 1.0f));
        g.setColour (on ? P.ink : P.dim);
        g.drawText (juce::String (kSlotNames[i]).toUpperCase(), r.withTrimmedBottom (6.0f), juce::Justification::centred, false);
        // the ring meter along the foot, and a pip when an effect is on
        const float m = std::min (1.0f, slotSm[(size_t) i]);
        g.setColour (kEmber.withAlpha (0.85f)); g.fillRect (r.getX() + 5.0f, r.getBottom() - 6.0f, (r.getWidth() - 10.0f) * m, 2.0f);
        g.setColour (P.line); g.drawLine (r.getX() + 5.0f, r.getBottom() - 5.0f, r.getRight() - 5.0f, r.getBottom() - 5.0f, 0.6f);
        if (fxOn) { g.setColour (kEmber); g.fillEllipse (r.getRight() - 9.0f, r.getY() + 4.0f, 3.5f, 3.5f); }
    }
    // the stems switch
    {
        const auto r = stemsRect();
        g.setColour (P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (kGold.withAlpha (0.6f)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
        g.setColour (P.ink);
        g.setFont (cinzel (8.5f).withExtraKerningFactor (0.1f));
        g.drawText (juce::String ("STEMS: ") + juce::String (kStemNames[param (pStems) > 0.5f ? 1 : 0]).toUpperCase(), r, juce::Justification::centred, false);
    }
    if (dropping)
    {
        g.setColour (P.accent.withAlpha (0.18f)); g.fillRect (12.0f, 12.0f, kCardW - 24.0f, kCardH - 24.0f);
        g.setColour (P.accent); g.drawRect (12.0f, 12.0f, kCardW - 24.0f, kCardH - 24.0f, 2.0f);
    }

    g.setColour (P.dim.withAlpha (0.7f));
    g.setFont (cinzel (8.0f).withExtraKerningFactor (0.2f));
    g.drawText ("THE HIT", juce::Rectangle<float> (tabRect (0).getX(), 367.0f, tabRect (2).getRight() - tabRect (0).getX(), 12.0f), juce::Justification::centred, false);
    g.drawText ("THE BANDS", juce::Rectangle<float> (tabRect (3).getX(), 367.0f, tabRect (5).getRight() - tabRect (3).getX(), 12.0f), juce::Justification::centred, false);
}

//==============================================================================
ForgeFireEditor::ForgeFireEditor (ForgeFireProcessor& p)
    : Editor (p, { "Forge-fire", kAbout, drawMark }), typed (p), stage (p), sound (p, Dsp::kMaxSeconds),
      set (p, "Forge-fire", [] (const sk::rite::TakeSet<ForgeFireProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<ForgeFireProcessor>::Out& out)
      {
          // the sound, at the plugin's rate
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const int srcLen = juce::jmin ((int) s.meta[2], (int) s.audio.size());
          const int len = juce::jmax (1, (int) (srcLen / ratio));
          std::vector<float> rs ((size_t) len);
          sk::resampleSinc (s.audio.data(), srcLen, ratio, rs.data(), len);

          // run a private engine in stem mode: the three bands, or the three layers of a hit
          const bool bands = s.params[(size_t) pStems] < 0.5f;
          auto d = std::make_unique<Dsp>();
          d->prepare (s.rate);
          d->setStemMode (true);
          d->setParams (s.params.data());
          const int lat = d->stemLatency (bands), base = bands ? 3 : 0;
          const int N = len + lat + (int) (6.0 * s.rate);
          std::array<std::vector<float>, 3> st;
          for (auto& v : st) v.reserve ((size_t) (len + (int) (s.rate * 2)));
          double o[8]; int quiet = 0;
          for (int i = 0; i < N; ++i)
          {
              if ((i & 1023) == 0 && cancel.load()) return false;
              const double x = i < len ? (double) rs[(size_t) i] : 0.0;
              d->process (x, x, o);
              if (i < lat) continue;
              double pk = 0.0;
              for (int k = 0; k < 3; ++k) { const double v = d->stem (base + k, 0); st[(size_t) k].push_back ((float) v); pk = juce::jmax (pk, std::abs (v)); }
              if (i >= len + lat) { quiet = pk < 1.0e-5 ? quiet + 1 : 0; if (quiet > (int) (0.3 * s.rate)) break; }
          }
          // trim the silent end together, then fade it; apply Output; keep the three in step and under the Ceiling
          size_t end = 0;
          for (auto& v : st) { size_t e = v.size(); while (e > 1 && std::abs (v[e - 1]) < 1.0e-4f) --e; end = juce::jmax (end, e); }
          end = juce::jmin (st[0].size(), end + (size_t) (0.02 * s.rate));
          const float gain = (float) sk::dbToLin (s.params[(size_t) pOutput]);
          const float ceil = (float) sk::dbToLin (s.params[(size_t) pCeiling]);
          float pk = 1.0e-9f;
          for (auto& v : st) { v.resize (end); for (auto& x : v) { x *= gain; pk = juce::jmax (pk, std::abs (x)); } }
          const float scale = pk > ceil ? ceil / pk : 1.0f;
          const size_t fade = juce::jmin (end, (size_t) (0.01 * s.rate));
          for (auto& v : st)
          {
              for (auto& x : v) x *= scale;
              for (size_t i = 0; i < fade; ++i) v[end - 1 - i] *= (float) i / (float) fade;
          }
          static const char* const names[2][3] = { { "Low", "Mid", "High" }, { "Attack", "Pump", "Sustain" } };
          for (int k = 0; k < 3; ++k) { out.labels.push_back (names[bands ? 0 : 1][k]); out.L.push_back (std::move (st[(size_t) k])); }
          return end > 1;
      })
{
    setStage (stage);

    // the seven dials on the ring (the bottom is the tabs'); a part's three knobs and Type are named by its effect
    static const struct { int field; const char* label; float deg; } dl[7] = {
        { fFx, "Effect", 315.0f }, { fMix, "Mix", 0.0f }, { fLevel, "Level", 45.0f }, { fA, "A", 90.0f },
        { fB, "B", 135.0f }, { fC, "C", 225.0f }, { fType, "Type", 270.0f } };
    for (int s = 0; s < kSlots; ++s)
        for (int i = 0; i < 7; ++i)
        {
            auto* n = node (slotParam (s, dl[i].field), dl[i].label, dl[i].deg);
            const int field = dl[i].field;
            if (field == fFx) { n->choiceFont = 8.0f; n->choiceBoxW = 50.0f; }
            if (field >= fA)
            {
                n->choiceFont = 8.0f; n->choiceBoxW = 54.0f;
                n->labelFn = [this, s, field] { return juce::String (knobLabel (fxOf (s), field)); };
                n->valueFn = [this, s, field] (double v) { return juce::String (knobText (fxOf (s), field, v)); };
            }
            dials[(size_t) s][(size_t) i] = n;
        }

    armButton = button ("ARM INPUT", [this] { typed.sendCommand (0); });
    armButton->setTooltip ("Arm, then play something on the track: it is recorded as your sound, and the chip below gives you its stems. Click again to cancel.");
    button ("NEXT PART", [this] { stage.sel = (stage.sel + 1) % kSlots; })->setTooltip ("Go to the next part: Attack, Pump, Sustain, Low, Mid, High.");
    soloButton = button ("SOLO", [this] { typed.setParamFromUi (pSolo, typed.getParam (pSolo) > 0.5f ? 0.0f : (float) (stage.sel + 1)); });
    soloButton->setTooltip ("Hear only the part you are looking at, after its effect. Go to the next part and the solo follows, so you can step through every part. Click again to hear everything.");

    chip.readyText = "DRAG BAND STEMS";
    chip.busyText = "RENDERING STEMS...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag the three stems (mono files) into your DAW or game project: Low, Mid and High, or Attack, Pump and Sustain (STEMS on the card). Right-click to save a copy.");
    setDragSet (chip);

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        msg = sound.load (f, err) ? "Bound: " + f.getFileNameWithoutExtension() : err;
        msgTicks = 30;
    };

    setting (pSense, "Sense");
    setting (pAtkLen, "Attack length");
    setting (pPumpLen, "Pump length");
    setting (pXLow, "Low crossover");
    setting (pXHigh, "High crossover");
    setting (pStems, "Export stems");
    setting (pWet, "Wet");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
    settingButton ("LOAD FILE", [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) { msg = e; msgTicks = 30; } }); });
    settingButton ("FORGET SOUND", [this] { sound.forget(); });

    showSlot (0);
}

void ForgeFireEditor::showSlot (int s)
{
    shown = s;
    for (int a = 0; a < kSlots; ++a)
        for (auto* n : dials[(size_t) a]) n->setVisible (a == s);
}

void ForgeFireEditor::tick()
{
    if (stage.sel != shown) showSlot (stage.sel);
    {
        const int so = juce::roundToInt (typed.getParam (pSolo));
        if (so > 0 && so - 1 != stage.sel) typed.setParamFromUi (pSolo, (float) (stage.sel + 1));   // the solo follows the part
        if (soloButton != nullptr) soloButton->setToggleState (so > 0, juce::dontSendNotification);
    }
    // the knobs of a part with no effect are dimmed
    const bool fxOff = fxOf (stage.sel) == xOff;
    for (int i = 3; i < 7; ++i) dials[(size_t) stage.sel][(size_t) i]->setAlpha (fxOff ? 0.42f : 1.0f);

    if (stage.haveView)
    {
        const auto& v = stage.view;
        auto* mix = dials[(size_t) stage.sel][1];
        mix->lit = std::min (1.0f, v.slot[(size_t) stage.sel] * 2.0f);   // Mix glows while its effect works
        mix->repaint();

        const bool changed = sound.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures) sound.captured();
        lastCaptures = v.captures;
        set.poll (changed, sound.hasSound());
        armButton->setToggleState (v.armed || v.recording, juce::dontSendNotification);
        armButton->setButtonText (v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT"));
    }
    chip.readyText = typed.getParam (pStems) > 0.5f ? "DRAG HIT STEMS" : "DRAG BAND STEMS";
    if (msgTicks > 0) --msgTicks;
}

void ForgeFireEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    const int sl = stage.sel;
    const int fx = fxOf (sl);
    s = juce::String (kSlotNames[sl]) << ": " << kFxNames[fx];
    if (fx != xOff) s << " (" << typeName (fx, juce::roundToInt (typed.getParam (slotParam (sl, fType)))) << ")";
    s << "   .   ";
    if (! sound.hasSound()) s << (stage.view.recording ? "recording..." : (stage.view.armed ? "armed: play something on the track" : "ARM INPUT or drop a sound for stems"));
    else s << sound.soundName() << " " << juce::String (sound.seconds(), 1) << " s, " << (set.busy() ? "rendering stems..." : "stems ready");
}
