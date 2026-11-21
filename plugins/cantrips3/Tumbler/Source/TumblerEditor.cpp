#include "TumblerEditor.h"
#include <algorithm>
#include <cmath>

using namespace tmb;

namespace
{
    const juce::Colour kGold (0xffb9a56b), kBrass (0xffd9a05a), kRust (0xff9a4a2a), kRed (0xffd9503a);

    void tumblerPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff0c0b0a);
        P.panel = juce::Colour (0xff161412);
        P.line = juce::Colour (0xff4b4436);
        P.ink = juce::Colour (0xfff0e3c4);
        P.dim = juce::Colour (0xffa39a7c);
        P.accent = juce::Colour (0xffd9a05a);
        P.accent2 = juce::Colour (0xfff0e3c4);
        P.glow = juce::Colour (0xffe8b878);
    }

    // the little mark beside the title: a key
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        g.drawEllipse (r.getX() + 1.0f, r.getY() + r.getHeight() * 0.5f - 4.0f, 8.0f, 8.0f, 1.4f);
        g.drawLine (r.getX() + 9.0f, r.getCentreY(), r.getRight() - 1.0f, r.getCentreY(), 1.4f);
        g.drawLine (r.getRight() - 4.0f, r.getCentreY(), r.getRight() - 4.0f, r.getCentreY() + 4.0f, 1.4f);
        g.drawLine (r.getRight() - 8.0f, r.getCentreY(), r.getRight() - 8.0f, r.getCentreY() + 3.0f, 1.4f);
    }

    const char* const kAbout =
        "Tumbler is a mechanism made of your own recordings. It never makes a sound of its own: it chooses, times and layers the clicks, pins, springs, scrapes, catches, servos, jams and releases you give it, and it remembers how it has been operated.\n\n"
        "Load recordings: drop sound files on the eight tiles (several files at once fill the tiles from the one you drop on), or click a tile, press ARM INPUT and play the sound on the track. Right-click a tile to clear it. An empty tile borrows the nearest recording (a jam from a catch, pitched down), so a handful of sounds is enough.\n\n"
        "The mechanism: a Lock (pins set one at a time), a Safe (wheels: dial ticks, a catch; a wrong number spins everything back), a Puzzle Box (stages that slide and catch), an Airlock (seals that whir and latch) or a Machine (gears that engage). Each attempt sets the next part, or fails: a slip (set parts come undone), a wrong setting, a jam you must struggle free from. Every failure wears it: looser, duller, and it fails more. The spring tightens as parts set, and your clicks rise in pitch with it. When every part is set the next action opens it. One more action on an open mechanism overwinds it, and it breaks.\n\n"
        "Operate it: PICK does one action, WRONG forces a failed one, JIGGLE works a jam free, SOLVE operates it by itself until it opens, breaks or gives up (Persistence), RESET starts a new mechanism. Set Trigger to Input Hits and every loud sound on the track does one action instead. The same seed gives the same sequence.\n\n"
        "The chip at the bottom gives you the whole sequence, from a fresh mechanism to the open door, as stereo files (Variations of them, each with its own seed).";
}

juce::AudioProcessorEditor* TumblerTraits::createEditor (sk::SkProcessorBase& p)
{
    tumblerPalette();
    return sk::rite::makeEditor<TumblerEditor> (static_cast<TumblerProcessor&> (p));
}

//==============================================================================
static constexpr float kCardW = 520.0f, kCardH = 420.0f;

TumblerStage::TumblerStage (TumblerProcessor& p) : Stage (p), typed (p) {}

void TumblerStage::filesDropped (const juce::StringArray& files, int x, int y)
{
    dropping = false;
    int slot = tileAt ({ (float) x, (float) y });
    if (slot < 0) slot = selected;
    for (auto& f : files)
    {
        if (! sk::render::isAudioFile (f)) continue;
        if (slot >= kSlots) break;
        if (onFile) onFile (slot, juce::File (f));
        ++slot;
    }
}

void TumblerStage::stageDown (juce::Point<float> p, const juce::MouseEvent& e)
{
    const int t = tileAt (p);
    if (t >= 0)
    {
        selected = t;
        if (e.mods.isPopupMenu()) sk::render::setMemorySlot (typed, t, {}, 48000.0, 0.0f);   // right-click: clear it
        return;
    }
    if (templateRect().contains (p)) { setParam (pTemplate, (float) ((juce::roundToInt (param (pTemplate)) + 1) % 5)); return; }
    if (partsRect().contains (p)) { setParam (pParts, (float) (3 + (juce::roundToInt (param (pParts)) - 3 + 1) % 6)); return; }
    if (triggerRect().contains (p)) { setParam (pTrigger, param (pTrigger) > 0.5f ? 0.0f : 1.0f); return; }
    static const int cmds[5] = { cmdPick, cmdSolve, cmdWrong, cmdJiggle, cmdReset };
    for (int i = 0; i < 5; ++i) if (buttonRect (i).contains (p)) { typed.sendCommand (cmds[i]); return; }
}

void TumblerStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    if (! haveView) return;
    for (int i = 0; i < 8; ++i) liftSm[(size_t) i] += ((view.set[(size_t) i] ? 1.0f : 0.0f) - liftSm[(size_t) i]) * 0.3f;
    doorSm += ((view.open ? 1.0f : 0.0f) - doorSm) * 0.15f;
    if (lastActions < 0) lastActions = view.actions;
    if (view.actions != lastActions) { lastActions = view.actions; flash = 1.0f; if (view.action == aJam || view.action == aSlip || view.action == aWrong || view.action == aOverwind) shake = 1.0f; }
    flash *= 0.9f; shake *= 0.85f;
}

void TumblerStage::drawMechanism (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    const int n = juce::jlimit (3, 8, haveView ? view.parts : juce::roundToInt (param (pParts)));
    const float wear = haveView ? view.wear : 0.0f, tens = haveView ? view.tension : 0.0f;
    const float x0 = 70.0f, x1 = 380.0f, base = 176.0f, top = 62.0f;
    const float dx = (x1 - x0) / (float) n;
    const float sh = shake * (std::sin (juce::Time::getMillisecondCounterHiRes() * 0.09) * 3.0f);
    // the housing
    g.setColour (P.line.withAlpha (0.8f)); g.drawRoundedRectangle (x0 - 22.0f + sh, top - 12.0f, x1 - x0 + 44.0f, base - top + 22.0f, 6.0f, 1.4f);
    // the spring over the parts: it tightens with the number set
    {
        juce::Path sp; const int coils = 14; const float sx = x0 - 10.0f + sh, ex = x1 + 10.0f + sh, sy = top - 2.0f;
        const float amp = 5.0f + 3.0f * (1.0f - tens);
        sp.startNewSubPath (sx, sy);
        for (int c = 1; c <= coils; ++c) sp.lineTo (sx + (ex - sx) * (float) c / (float) coils - (ex - sx) * 0.12f * tens * (float) c / (float) coils, sy + (c % 2 ? -amp : amp));
        g.setColour (kBrass.withAlpha (0.55f + 0.4f * tens)); g.strokePath (sp, juce::PathStrokeType (1.4f));
    }
    for (int i = 0; i < n; ++i)
    {
        const float cx = x0 + dx * ((float) i + 0.5f) + sh;
        const float lift = liftSm[(size_t) i] * 26.0f;
        const juce::Rectangle<float> pin (cx - 9.0f, top + 22.0f - lift, 18.0f, 70.0f);
        const bool set = liftSm[(size_t) i] > 0.5f;
        g.setColour (juce::Colour (0xff1a1713)); g.fillRoundedRectangle (cx - 12.0f, top + 14.0f, 24.0f, base - top - 6.0f, 3.0f);   // the channel
        const juce::Colour body = kGold.interpolatedWith (kRust, wear * 0.8f);
        g.setColour (body.withAlpha (set ? 0.95f : 0.6f)); g.fillRoundedRectangle (pin, 3.0f);
        if (set) { sk::rite::glow (g, pin.getCentre(), 22.0f, P.glow, 0.25f + 0.3f * flash); }
        g.setColour (P.bg.withAlpha (0.8f)); g.drawRoundedRectangle (pin, 3.0f, 1.0f);
        // wear: cracks
        if (wear > 0.15f)
        {
            g.setColour (juce::Colour (0xff0a0807).withAlpha (0.8f));
            const float cy = pin.getY() + 14.0f + 20.0f * (float) ((i * 37) % 3);
            g.drawLine (pin.getX() + 2.0f, cy, pin.getRight() - 4.0f, cy + 7.0f * wear, 1.0f);
            if (wear > 0.5f) g.drawLine (pin.getRight() - 3.0f, cy + 12.0f, pin.getX() + 4.0f, cy + 20.0f, 1.0f);
        }
        g.setColour (P.dim.withAlpha (0.7f)); g.setFont (sk::rite::mono (8.0f));
        g.drawText (juce::String (i + 1), juce::Rectangle<float> (cx - 10.0f, base + 4.0f, 20.0f, 10.0f), juce::Justification::centred, false);
    }
    // the door: swings when it opens; a red cross when jammed; broken
    const float doorX = 410.0f, doorW = 44.0f, doorH = base - top + 10.0f;
    const float w = doorW * (1.0f - 0.8f * doorSm);
    g.setColour (juce::Colour (0xff1a1713)); g.fillRect (doorX, top - 6.0f, doorW, doorH);
    g.setColour ((haveView && view.broken ? P.dim : kBrass).withAlpha (0.8f)); g.fillRect (doorX, top - 6.0f, w, doorH);
    g.setColour (P.bg); g.drawRect (doorX, top - 6.0f, doorW, doorH, 1.2f);
    if (haveView && view.open) sk::rite::glow (g, { doorX + doorW * 0.6f, top + doorH * 0.5f }, 34.0f, P.glow, 0.35f);
    if (haveView && view.jam)
    {
        g.setColour (kRed.withAlpha (0.9f)); g.drawLine (x0 - 12.0f + sh, top, x1 + 12.0f + sh, base, 3.0f); g.drawLine (x0 - 12.0f + sh, base, x1 + 12.0f + sh, top, 3.0f);
    }
    if (haveView && view.broken) { g.setColour (kRed.withAlpha (0.8f)); g.drawLine (doorX, top, doorX + doorW, top + doorH - 6.0f, 2.0f); }
    // the state in words
    static const char* const names[12] = { "READY", "TRYING", "SET", "SLIPPED", "WRONG", "JAMMED", "FREE", "STRUGGLING", "TURNING", "OPEN", "OVERWOUND", "BROKEN" };
    if (haveView)
    {
        g.setColour (view.jam ? kRed : P.accent); g.setFont (sk::rite::cinzel (9.5f).withExtraKerningFactor (0.15f));
        g.drawText (view.broken ? "BROKEN" : view.open ? "OPEN" : view.jam ? "JAMMED" : names[juce::jlimit (0, 11, view.action)], juce::Rectangle<float> (38.0f, 188.0f, 200.0f, 12.0f), juce::Justification::centredLeft, false);
        if (view.auto_) { g.setColour (P.dim); g.drawText ("SOLVING", juce::Rectangle<float> (300.0f, 188.0f, 130.0f, 12.0f), juce::Justification::centredRight, false); }
    }
}

void TumblerStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    if (! built) { built = true; card = sk::card::makeCard ((int) kCardW, (int) kCardH, pal().bg, kGold); }
    const auto& P = pal();
    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));

    auto pill = [&] (juce::Rectangle<float> r, const juce::String& text, bool on)
    {
        g.setColour (P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (on ? P.accent : kGold.withAlpha (0.55f)); g.drawRoundedRectangle (r, 3.0f, on ? 1.6f : 1.0f);
        g.setColour (on ? P.ink : P.dim); g.setFont (cinzel (8.5f).withExtraKerningFactor (0.1f));
        g.drawText (text.toUpperCase(), r, juce::Justification::centred, false);
    };
    pill (templateRect(), kTemplateNames[juce::jlimit (0, 4, juce::roundToInt (param (pTemplate)))], false);
    pill (partsRect(), juce::String (juce::roundToInt (param (pParts))) + " parts", false);
    pill (triggerRect(), kTriggerNames[param (pTrigger) > 0.5f ? 1 : 0], param (pTrigger) > 0.5f);

    drawMechanism (g);

    // the eight tiles
    for (int i = 0; i < kSlots; ++i)
    {
        const auto r = tileRect (i);
        const bool sel = i == selected, armed = haveView && view.armed == i;
        const float lvl = haveView ? juce::jlimit (0.0f, 1.0f, view.slotLevel[(size_t) i] * 2.0f) : 0.0f;
        g.setColour (P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 3.0f);
        if (lvl > 0.02f) { g.setColour (P.glow.withAlpha (0.35f * lvl)); g.fillRoundedRectangle (r, 3.0f); }
        g.setColour (armed ? kRed : (sel ? P.accent : kGold.withAlpha (0.45f))); g.drawRoundedRectangle (r, 3.0f, sel || armed ? 1.8f : 1.0f);
        if (filled[(size_t) i])
        {
            juce::Path w; const float mid = r.getY() + 26.0f;
            for (int k = 0; k < 40; ++k) { const float a = peaks[(size_t) i][(size_t) k] * 18.0f, x = r.getX() + 3.0f + (float) k * (r.getWidth() - 6.0f) / 40.0f; w.addRectangle (x, mid - a, 0.9f, 2.0f * a + 0.6f); }
            g.setColour (P.ink.withAlpha (0.85f)); g.fillPath (w);
        }
        else { g.setColour (P.dim.withAlpha (0.5f)); g.setFont (cinzel (8.0f)); g.drawText ("drop", r.withHeight (46.0f), juce::Justification::centred, false); }
        g.setColour (sel ? P.ink : P.dim); g.setFont (cinzel (7.5f).withExtraKerningFactor (0.08f));
        g.drawText (juce::String (kRoleNames[i]).toUpperCase(), r.withTrimmedTop (r.getHeight() - 14.0f), juce::Justification::centred, false);
    }
    // the buttons
    static const char* const labels[5] = { "Pick", "Solve", "Wrong", "Jiggle", "Reset" };
    for (int i = 0; i < 5; ++i) pill (buttonRect (i), labels[i], i == 1 && haveView && view.auto_);
    if (dropping)
    {
        g.setColour (P.accent.withAlpha (0.18f)); g.fillRect (12.0f, 12.0f, kCardW - 24.0f, kCardH - 24.0f);
        g.setColour (P.accent); g.drawRect (12.0f, 12.0f, kCardW - 24.0f, kCardH - 24.0f, 2.0f);
    }
}

//==============================================================================
TumblerEditor::TumblerEditor (TumblerProcessor& p)
    : Editor (p, { "Tumbler", kAbout, drawMark }), typed (p), stage (p),
      set (p, "Tumbler", [] (const sk::rite::TakeSet<TumblerProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<TumblerProcessor>::Out& out)
      {
          // the whole sequence, from a fresh mechanism to the open door (or the break, or the giving up), once for each variation
          bool any = false;
          for (int k = 0; k < kSlots; ++k) if ((size_t) (2 + k * 3) < s.meta.size() && s.meta[(size_t) (2 + k * 3)] > 64.0f) any = true;
          if (! any) return false;
          const int count = juce::jlimit (1, 6, juce::roundToInt (s.params[(size_t) pVariations]));
          for (int k = 0; k < count; ++k)
          {
              auto q = s.params;
              q[(size_t) pSeed] = (float) (((int) q[(size_t) pSeed] + k) % 100);
              auto d = std::make_unique<Dsp>();
              d->prepare (s.rate);
              d->setParams (q.data());
              d->loadPacked (s.audio, s.meta);
              d->command (cmdSolve);
              const int lat = d->getLatencySamples();
              std::vector<float> L, R; double o[8]; int quiet = 0;
              const int maxN = (int) (60.0 * s.rate);
              for (int i = 0; i < maxN; ++i)
              {
                  if ((i & 1023) == 0 && cancel.load()) return false;
                  d->process (0.0, 0.0, o);
                  if (i < lat) continue;
                  L.push_back ((float) o[0]); R.push_back ((float) o[1]);
                  if (d->idle()) { if (++quiet > (int) (0.4 * s.rate)) break; } else quiet = 0;
              }
              size_t end = L.size(); while (end > 1 && std::abs (L[end - 1]) < 1.0e-4f && std::abs (R[end - 1]) < 1.0e-4f) --end;
              end = juce::jmin (L.size(), end + (size_t) (0.05 * s.rate));
              L.resize (end); R.resize (end);
              const size_t fade = juce::jmin (end, (size_t) (0.02 * s.rate));
              for (size_t i = 0; i < fade; ++i) { const float g = (float) i / (float) fade; L[end - 1 - i] *= g; R[end - 1 - i] *= g; }
              out.labels.push_back ("Sequence " + juce::String (k + 1)); out.L.push_back (std::move (L)); out.R.push_back (std::move (R));
          }
          return true;
      })
{
    setStage (stage);

    auto place = [this] (int param, const char* label, float cx, float cy) { auto* n = node (param, label, 0.0f); n->setBounds ((int) (20.0f + cx - 42.0f), (int) (70.0f + cy - 42.0f), 84, 84); };
    place (pSkill,   "Skill",      110.0f, 372.0f);
    place (pWear,    "Wear",       210.0f, 372.0f);
    place (pPace,    "Pace",       310.0f, 372.0f);
    place (pLoose,   "Looseness",  410.0f, 372.0f);

    armButton = button ("ARM INPUT", [this] { typed.sendCommand (stage.selected); });
    armButton->setTooltip ("Click a tile, press this, then play the recording on the track: it is kept in that tile. Press again to cancel. (Or drop files on the tiles.)");

    chip.readyText = "DRAG THE SEQUENCE";
    chip.busyText = "RENDERING THE SEQUENCE...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { for (bool f : stage.filled) if (f) return set.busy(); return false; };   // idle with no recordings: not "rendering"
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag the files into your DAW or game project: the whole sequence, from a fresh mechanism to the open door, once per variation (Variations, in the gear). Stereo files. Right-click to save a copy.");
    setDragSet (chip);

    stage.onFile = [this] (int slot, const juce::File& f)
    {
        juce::String err;
        msg = sk::render::loadFileToSlot (typed, f, slot, Dsp::kMaxSeconds, err) ? juce::String (kRoleNames[slot]) + ": " + f.getFileNameWithoutExtension() : err;
        msgTicks = 30;
    };

    setting (pTension, "Spring");
    setting (pTrigger, "Trigger");
    setting (pSens, "Sensitivity");
    setting (pStart, "Solve on play");
    setting (pPersist, "Persistence");
    setting (pSeed, "Seed");
    setting (pVariations, "Variations");
    setting (pDry, "Dry");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    settingsPage();
    outputSettings();
}

void TumblerEditor::refreshPeaks()
{
    std::vector<float> a, m;
    for (auto& f : stage.filled) f = false;
    for (auto& pk : stage.peaks) pk.fill (0.0f);
    if (! typed.readMemory (a, m) || m.size() < 2) return;
    size_t off = 0;
    for (int s = 0; s < (int) m[1] && s < kSlots && (size_t) (2 + s * 3 + 2) < m.size(); ++s)
    {
        const int len = (int) m[(size_t) (2 + s * 3)];
        if (len > 0 && off + (size_t) len <= a.size())
        {
            stage.filled[(size_t) s] = true;
            float pk = 1.0e-6f;
            for (int b = 0; b < 40; ++b)
            {
                const int i0 = (int) ((juce::int64) b * len / 40), i1 = juce::jmax (i0 + 1, (int) ((juce::int64) (b + 1) * len / 40));
                float mx = 0.0f; for (int i = i0; i < i1 && i < len; ++i) mx = juce::jmax (mx, std::abs (a[off + (size_t) i]));
                stage.peaks[(size_t) s][(size_t) b] = mx; pk = juce::jmax (pk, mx);
            }
            for (auto& v : stage.peaks[(size_t) s]) v /= pk;
        }
        off += (size_t) juce::jmax (0, len);
    }
}

void TumblerEditor::footer (juce::String& left, juce::String& right)
{
    if (! stage.haveView) { left = "ATTEMPTS"; right = "WEAR"; return; }
    const auto& v = stage.view;
    left = "ATTEMPTS " + juce::String (v.attempts) + "   SET " + juce::String (v.nSet) + " OF " + juce::String (v.parts);
    right = "WEAR " + juce::String (juce::roundToInt (100.0f * v.wear)) + " %";
}

void TumblerEditor::tick()
{
    if (stage.haveView)
    {
        const auto& v = stage.view;
        bool any = false; for (bool f : stage.filled) any = any || f;
        if (v.memVersion != lastMem) { lastMem = v.memVersion; refreshPeaks(); any = false; for (bool f : stage.filled) any = any || f; set.poll (true, any); }
        else set.poll (false, any);
        lastCaptures = v.captures;
        armButton->setToggleState (v.armed >= 0, juce::dontSendNotification);
        armButton->setButtonText (v.recording ? "RECORDING" : (v.armed >= 0 ? "ARMED..." : "ARM INPUT"));
    }
    if (msgTicks > 0) --msgTicks;
}

void TumblerEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    int n = 0; for (bool f : stage.filled) if (f) ++n;
    if (n == 0) { s = "drop recordings on the tiles, or click a tile and ARM INPUT"; return; }
    s = juce::String (n) + " of 8 recordings, " + (set.busy() ? "rendering the sequence..." : "sequence ready");
}
