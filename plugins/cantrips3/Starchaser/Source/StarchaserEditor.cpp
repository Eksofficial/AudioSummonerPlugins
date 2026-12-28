#include "StarchaserEditor.h"
#include <algorithm>
#include <cmath>

using namespace stc;

namespace
{
    sk::rite::Palette& night() { static sk::rite::Palette p; return p; }   // the sky stays a night sky in the light mode

    void starchaserPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff0b0f1c);
        P.panel = juce::Colour (0xff151b2f);
        P.line = juce::Colour (0xff36405e);
        P.ink = juce::Colour (0xffe9edf8);
        P.dim = juce::Colour (0xff8c96b4);
        P.accent = juce::Colour (0xff62cfc6);
        P.accent2 = juce::Colour (0xffb7a0f2);
        P.glow = juce::Colour (0xfff2f5ff);
        night() = P;
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

    constexpr int kRowX = 26, kRowY = 256, kRowH = 32;   // the eight rows

    // the mark beside the title: a star with a ring
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        const auto m = r.getCentre();
        g.fillEllipse (m.x - 2.2f, m.y - 2.2f, 4.4f, 4.4f);
        g.drawEllipse (m.x - 6.0f, m.y - 6.0f, 12.0f, 12.0f, 1.2f);
        g.fillEllipse (r.getX() + 1.0f, r.getBottom() - 4.0f, 2.0f, 2.0f);
        g.fillEllipse (r.getRight() - 3.0f, r.getY() + 1.0f, 2.0f, 2.0f);
    }

    const char* const kAbout =
        "Starchaser builds an ambience bed out of your own one-shots. It never makes a sound of its own: it chooses when each of your recordings happens, how high, how loud, how far away and where in the stereo field, over a day.\n\n"
        "Load recordings: drop sound files on the rows (several at once fill the rows from the one you drop on), press LOAD, or press ARM and play the sound on the track. CLEAR empties a row; BACK brings the sound back while the window is open. A bird, a drip, a creak, a distant bell: anything short.\n\n"
        "Each sound has a Habit (when in the day it likes to happen: dawn, midday, dusk, night...), a Rate (how many times a minute at its busiest hour) and a Level. The bed is Day Length seconds long and lays Span hours, from Start Hour, over that time.\n\n"
        "Every star in the sky is one play of one recording. Colour is the sound, height is its pitch, size is its level. Click a row to select its sound, then click the empty sky to place a star of your own at that time and pitch; right-click a star to remove it. Flurries make a few more of a sound close together.\n\n"
        "SCATTER rolls a new sky (a new Seed); the same seed always makes the same sky. AUDITION plays the bed on the track. With LOOP on, the bed has no seam, and the files you drag out loop: sounds that ring past the end carry over to the start. Play with song, in the gear, starts it with the song.";
}

juce::AudioProcessorEditor* StarchaserTraits::createEditor (sk::SkProcessorBase& p)
{
    starchaserPalette();
    return sk::rite::makeEditor<StarchaserEditor> (static_cast<StarchaserProcessor&> (p));
}

//==============================================================================
juce::Colour StarchaserStage::slotColour (int s)
{
    static const juce::uint32 c[kSlots] = { 0xff62cfc6, 0xffb7a0f2, 0xffdfe8ff, 0xfff0c27a, 0xfff08fb4, 0xff8fe0a0, 0xff7fb8ff, 0xffe58a7a };
    return juce::Colour (c[juce::jlimit (0, kSlots - 1, s)]);
}

StarchaserStage::StarchaserStage (StarchaserProcessor& p) : Stage (p), typed (p) {}

float StarchaserStage::pitchRange() const { return juce::jlimit (4.0f, 12.0f, param (pSpread) * 2.2f); }

void StarchaserStage::stageDown (juce::Point<float> p, const juce::MouseEvent& e)
{
    const auto sky = skyRect();
    const float x0 = sky.getX() + 12.0f, w = sky.getWidth() - 24.0f, yTop = sky.getY() + 12.0f, h = sky.getHeight() - 40.0f;
    const float a = juce::jlimit (0.0f, 1.0f, (p.x - x0) / w), pr = pitchRange();
    const float st = juce::jlimit (-24.0f, 24.0f, (0.5f - (p.y - yTop) / h) * 2.0f * pr);
    if (e.mods.isPopupMenu()) typed.postEvent (evRemoveStar, a, 0.04f, st);
    else if (! mayPlace || mayPlace()) typed.postEvent (evAddStar, a, (float) selected, st);
}

void StarchaserStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
}

void StarchaserStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = night();
    const auto sky = skyRect();

    // the sky
    g.setGradientFill (juce::ColourGradient (P.panel.brighter (0.08f), sky.getX(), sky.getY(), P.bg, sky.getX(), sky.getBottom(), false));
    grimoire::fillBox (g, sky, 5.0f);
    g.setColour (P.line.withAlpha (0.8f)); grimoire::drawBox (g, sky, 5.0f, 1.0f);
    // faint dust (fixed, from a tiny hash)
    for (int i = 0; i < 90; ++i)
    {
        const unsigned h = (unsigned) i * 2654435761u + 7u;
        const float x = sky.getX() + 4.0f + (float) ((h >> 3) % 830), y = sky.getY() + 4.0f + (float) ((h >> 14) % 140);
        g.setColour (P.dim.withAlpha (0.12f + 0.12f * (float) ((h >> 8) & 3) / 3.0f)); g.fillRect (x, y, 1.0f, 1.0f);
    }

    const float x0 = sky.getX() + 12.0f, w = sky.getWidth() - 24.0f, yTop = sky.getY() + 12.0f, h = sky.getHeight() - 40.0f, yBot = yTop + h;
    const float start = param (pStart), span = juce::jmax (1.0f, param (pSpan)), pr = pitchRange();

    // hours along the bottom
    const float step = span <= 6.0f ? 1.0f : (span <= 12.0f ? 2.0f : 3.0f);
    g.setFont (mono (8.5f));
    for (float hr = std::ceil (start / step) * step; hr <= start + span + 1.0e-3f; hr += step)
    {
        const float x = x0 + w * (hr - start) / span;
        g.setColour (P.line.withAlpha (0.6f)); g.drawLine (x, yBot + 6.0f, x, yBot + 11.0f, 1.0f);
        g.setColour (P.dim.withAlpha (0.8f));
        g.drawText (juce::String ((int) std::fmod (hr, 24.0f)) + "h", juce::Rectangle<float> (x - 14.0f, yBot + 12.0f, 28.0f, 11.0f), juce::Justification::centred, false);
    }
    g.setColour (P.line.withAlpha (0.5f)); g.drawLine (x0, yBot + 6.0f, x0 + w, yBot + 6.0f, 1.0f);

    // the sun: a dashed arc over the daylight hours
    {
        juce::Path arc; bool open = false;
        for (int i = 0; i <= 120; ++i)
        {
            const float u = (float) i / 120.0f, hour = std::fmod (start + span * u, 24.0f);
            const double v = habitAt (7, hour);
            if (v < 0.02) { open = false; continue; }
            const float x = x0 + w * u, y = yBot - 6.0f - (float) v * h * 0.55f;
            if (! open) { arc.startNewSubPath (x, y); open = true; } else arc.lineTo (x, y);
        }
        juce::Path dashed; const float dl[2] = { 4.0f, 5.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, arc, dl, 2);
        g.setColour (P.dim.withAlpha (0.55f)); g.fillPath (dashed);
    }

    // the stars
    const float pos = haveView ? view.pos : 0.0f;
    const bool playing = haveView && view.playing;
    const float len = juce::jmax (1.0f, param (pLength));
    if (haveView)
    {
        for (int i = 0; i < view.nDots; ++i)
        {
            const auto& d = view.dots[(size_t) i];
            const float x = x0 + w * d.x, y = yTop + h * (0.5f - juce::jlimit (-0.5f, 0.5f, d.y / (2.0f * pr)));
            const auto col = slotColour (d.slot);
            // lit when the line has just passed it
            float lit = 0.0f;
            if (playing) { const float ago = (pos - d.x) * len; if (ago >= 0.0f && ago < 1.6f) lit = std::exp (-ago * 2.2f); }
            const float rad = 1.6f + 2.2f * std::sqrt (juce::jlimit (0.0f, 1.0f, d.gain)) + 2.0f * lit;
            if (lit > 0.05f) glow (g, { x, y }, rad * 3.5f, col, 0.5f * lit);
            g.setColour (col.withAlpha (playing && d.x > pos ? 0.55f : 0.85f)); g.fillEllipse (x - rad, y - rad, rad * 2.0f, rad * 2.0f);
            if (d.star)
            {
                g.setColour (col.withAlpha (0.9f)); g.drawEllipse (x - rad - 3.0f, y - rad - 3.0f, (rad + 3.0f) * 2.0f, (rad + 3.0f) * 2.0f, 1.2f);
                g.setColour (P.glow); g.fillEllipse (x - 1.2f, y - 1.2f, 2.4f, 2.4f);
            }
        }
        if (view.nDots == 0)
        {
            g.setColour (P.dim); g.setFont (cinzel (10.0f).withExtraKerningFactor (0.2f));
            g.drawText ("NO SOUNDS YET: DROP RECORDINGS ON THE ROWS", sky.reduced (20.0f), juce::Justification::centred, false);
        }
        if (playing)
        {
            const float x = x0 + w * pos;
            g.setColour (P.glow.withAlpha (0.55f)); g.drawLine (x, yTop - 4.0f, x, yBot + 4.0f, 1.0f);
        }
    }
    // the middle pitch line, very faint
    g.setColour (P.line.withAlpha (0.35f)); g.drawLine (x0, yTop + h * 0.5f, x0 + w, yTop + h * 0.5f, 0.6f);
    g.setColour (P.dim.withAlpha (0.7f)); g.setFont (mono (8.5f));
    g.drawText ("+" + juce::String (pr, 0) + " st", juce::Rectangle<float> (sky.getX() + 6.0f, yTop - 8.0f, 50.0f, 10.0f), juce::Justification::centredLeft, false);
    g.drawText ("-" + juce::String (pr, 0) + " st", juce::Rectangle<float> (sky.getX() + 6.0f, yBot - 4.0f, 50.0f, 10.0f), juce::Justification::centredLeft, false);
}

//==============================================================================
StarRow::StarRow (StarchaserProcessor& p, int s) : typed (p), slot (s), rate (p, pRate0 + s), level (p, pLvl0 + s)
{
    for (auto* c : { &arm, &load, &clear }) addAndMakeVisible (*c);
    addAndMakeVisible (rate); addAndMakeVisible (level);
    rate.valueW = level.valueW = 36.0f;
    rate.text = [] (double v) { return juce::String (v, 1); };
    level.text = [] (double v) { return juce::String (std::abs (v) < 0.05 ? 0.0 : v, 1); };
    load.setTooltip ("Load a sound file into this row (or drop one on it).");
    setTooltip ("Click to select this sound: a star you place in the sky plays it. Drop a sound file here to load it.");
}

void StarRow::show (const State& s)
{
    const float lv = std::round (s.level * 20.0f) / 20.0f;
    if (shownOnce && s.name == state.name && s.filled == state.filled && s.selected == state.selected && s.dropHere == state.dropHere && s.canUndo == state.canUndo && s.arm == state.arm && lv == state.level) return;
    state = s; state.level = lv; shownOnce = true;
    arm.setButtonText (s.arm == 2 ? "REC" : "ARM");
    arm.setToggleState (s.arm != 0, juce::dontSendNotification);
    arm.setTooltip (s.arm == 0 ? "Arm, then play the sound on the track: it is recorded into this row." : "Click again to cancel.");
    const bool back = ! s.filled && s.canUndo;
    clear.setButtonText (back ? "BACK" : "CLEAR");
    clear.setTooltip (back ? "Bring back the sound you cleared." : "Empty this row. BACK brings the sound back while the window is open.");
    sk::rite::wide::setEnabledLook (clear, s.filled || back);
    for (juce::Component* c : { (juce::Component*) &rate, (juce::Component*) &level }) c->setAlpha (s.filled ? 1.0f : 0.42f);   // (quiet with no sound, but you can set them first)
    repaint();
}

void StarRow::resized()
{
    const int h = getHeight(), y = (h - 24) / 2;
    int x = kName + 4 + kHabit + 6;
    rate.setBounds (x, 0, kRate, h); x += kRate + 4;
    level.setBounds (x, 0, kLevel, h); x += kLevel + 6;
    arm.setBounds (x, y, 48, 24); x += 51;
    load.setBounds (x, y, 53, 24); x += 55;
    clear.setBounds (x, y, 60, 24);
}

void StarRow::paint (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto col = skc::parch() ? StarchaserStage::slotColour (slot).darker (0.55f) : StarchaserStage::slotColour (slot);
    const auto b = juce::Rectangle<float> (0.0f, 1.0f, (float) kName, (float) getHeight() - 2.0f);
    g.setColour (P.bg.withAlpha (0.75f)); grimoire::fillBox (g, b, 3.0f);
    if (state.selected || state.dropHere || state.level > 0.02f) { g.setColour (col.withAlpha (state.dropHere ? 0.35f : (state.selected ? 0.14f : 0.0f) + 0.3f * state.level)); grimoire::fillBox (g, b, 3.0f); }
    g.setColour (state.selected ? col : P.line); grimoire::drawBox (g, b.reduced (0.5f), 3.0f, state.selected ? 1.6f : 1.0f);
    const float cy = b.getCentreY();
    if (state.filled)
    {
        juce::Path wv;
        for (int k = 0; k < 48; ++k) { const float a = peaks[(size_t) k] * (b.getHeight() * 0.5f - 3.0f), x = 20.0f + (float) k * ((float) kName - 26.0f) / 48.0f; wv.addRectangle (x, cy - a, 1.4f, 2.0f * a + 0.6f); }
        g.setColour (col.withAlpha (0.30f)); g.fillPath (wv);
        g.setColour (col); g.fillEllipse (7.0f, cy - 4.0f, 8.0f, 8.0f);
    }
    else { g.setColour (col.withAlpha (0.8f)); g.drawEllipse (7.5f, cy - 3.5f, 7.0f, 7.0f, 1.2f); }
    g.setColour (state.filled ? P.ink : P.dim); g.setFont (mono (10.5f, 0.0f));
    g.drawText (state.dropHere ? juce::String ("drop it here") : (state.filled ? state.name : juce::String ("empty")), juce::Rectangle<float> (21.0f, 0.0f, (float) kName - 26.0f, (float) getHeight()), juce::Justification::centredLeft, true);

    const auto hr = habitRect().toFloat();
    const float a = state.filled ? 1.0f : 0.42f;
    g.setColour (P.bg.withAlpha (0.8f)); grimoire::fillBox (g, hr, 3.0f);
    g.setColour (P.line.withMultipliedAlpha (a)); grimoire::drawBox (g, hr.reduced (0.5f), 3.0f, 1.0f);
    g.setColour (P.ink.withMultipliedAlpha (a)); g.setFont (cinzel (10.0f).withExtraKerningFactor (0.04f));
    g.drawFittedText (juce::String (kHabitNames[juce::jlimit (0, 9, juce::roundToInt (typed.getParam (pHabit0 + slot)))]).toUpperCase(), habitRect().reduced (4, 0), juce::Justification::centred, 1, 0.8f);
}

void StarRow::mouseDown (const juce::MouseEvent& e)
{
    if (onSelect) onSelect();
    if (habitRect().contains (e.getPosition())) habitMenu();
}

void StarRow::habitMenu()
{
    juce::PopupMenu m;
    m.setLookAndFeel (&getLookAndFeel());
    m.addSectionHeader ("Habit: when it happens");
    const int now = juce::roundToInt (typed.getParam (pHabit0 + slot));
    for (int i = 0; i < 10; ++i) m.addItem (i + 1, juce::String (kHabitNames[i]) + ": " + kHabitHint[i], true, i == now);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (habitRect())),
        [safe = juce::Component::SafePointer<StarRow> (this)] (int r) { if (safe != nullptr && r > 0) { sk::rite::wide::setOnce (safe->typed, pHabit0 + safe->slot, (float) (r - 1)); safe->repaint(); } });
}

//==============================================================================
StarchaserEditor::StarchaserEditor (StarchaserProcessor& p)
    : Window (p, sk::rite::wide::spec ("Starchaser", kAbout, drawMark, "a day made of your own sounds")), typed (p), stage (p),
      set (p, "Starchaser", [] (const sk::rite::TakeSet<StarchaserProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<StarchaserProcessor>::Out& out)
      {
          // the whole bed, once for each variation (each from the next seed); a loop is exactly Day Length long
          bool any = false;
          for (int k = 0; k < kSlots; ++k) if ((size_t) (2 + k * 3) < s.meta.size() && s.meta[(size_t) (2 + k * 3)] > 256.0f) any = true;
          if (! any) return false;
          const double length = s.params[(size_t) pLength];
          const int fit = juce::jmax (1, (int) (600.0 / juce::jmax (10.0, length)));
          const int count = juce::jmin (fit, juce::jlimit (1, 6, juce::roundToInt (s.params[(size_t) pVariations])));
          const bool loop = s.params[(size_t) pLoop] > 0.5f;
          for (int k = 0; k < count; ++k)
          {
              auto q = s.params;
              q[(size_t) pSeed] = (float) (((int) q[(size_t) pSeed] + k) % 1000);
              q[(size_t) pDry] = 0.0f; q[(size_t) pAuto] = 0.0f;
              auto d = std::make_unique<Dsp>();
              d->prepare (s.rate);
              d->setParams (q.data());
              d->loadPacked (s.audio, s.meta);
              d->setExact (true);
              d->command (cmdPlay);
              const int lat = d->getLatencySamples();
              const int want = (int) (length * s.rate);
              std::vector<float> L, R; double o[8];
              L.reserve ((size_t) want + 48000); R.reserve ((size_t) want + 48000);
              const int maxN = loop ? want : want + (int) (9.0 * s.rate);
              for (int i = 0; i < maxN + lat; ++i)
              {
                  if ((i & 4095) == 0 && cancel.load()) return false;
                  d->process (0.0, 0.0, o);
                  if (i < lat) continue;
                  L.push_back ((float) o[0]); R.push_back ((float) o[1]);
                  if (! loop && d->idle() && (int) L.size() > want) break;
              }
              if (! loop)
              {
                  size_t end = L.size(); while (end > 1 && std::abs (L[end - 1]) < 1.0e-4f && std::abs (R[end - 1]) < 1.0e-4f) --end;
                  end = juce::jmin (L.size(), end + (size_t) (0.05 * s.rate));
                  L.resize (end); R.resize (end);
                  const size_t fade = juce::jmin (end, (size_t) (0.02 * s.rate));
                  for (size_t i = 0; i < fade; ++i) { const float g = (float) i / (float) fade; L[end - 1 - i] *= g; R[end - 1 - i] *= g; }
              }
              out.labels.push_back ("Bed " + juce::String (k + 1) + (loop ? " (loops)" : "")); out.L.push_back (std::move (L)); out.R.push_back (std::move (R));
          }
          return true;
      })
{
    enableLightMode (starchaserPalette);   // the Light mode row, first in the settings
    setStage (stage);
    at (stage, { 20, 72, 840, 150 });

    plateAt ({ 20, 230, 586, 290 }, "SOUNDS");
    static const struct { int x, w; } cols[3] = { { StarRow::kName + 4, StarRow::kHabit }, { StarRow::kName + StarRow::kHabit + 10, StarRow::kRate }, { StarRow::kName + StarRow::kHabit + StarRow::kRate + 14, StarRow::kLevel } };
    for (int i = 0; i < 3; ++i) at (heads[(size_t) i], { kRowX + cols[i].x + 4, 233, cols[i].w, 20 });
    for (int i = 0; i < kSlots; ++i)
    {
        auto& r = rows[(size_t) i];
        r = std::make_unique<StarRow> (p, i);
        at (*r, { kRowX, kRowY + i * kRowH, 574, kRowH - 2 });
        r->onSelect = [this, i] { stage.selected = i; showRows(); };
        r->arm.onClick = [this, i] { stage.selected = i; typed.sendCommand (i); };
        r->load.onClick = [this, i] { stage.selected = i; browse (i); };
        r->clear.onClick = [this, i] { stage.selected = i; clearOrBack (i); };
    }

    plateAt ({ 614, 230, 246, 92 }, {});
    dial (pLength,  "Length",   646, 236, 58);
    dial (pDensity, "Density",  706, 236, 58);
    dial (pDepth,   "Distance", 767, 236, 58);
    dial (pOutput,  "Output",   827, 236, 58);
    plateAt ({ 614, 328, 246, 192 }, "THE SKY");
    static const struct { int param; const char* label; } r[9] = { { pStart, "Start hour" }, { pSpan, "Span" }, { pClump, "Flurries" }, { pSpread, "Pitch spread" }, { pGap, "Spacing" },
                                                                   { pVary, "Level variation" }, { pWidth, "Width" }, { pRoom, "Room" }, { pVariations, "Variations" } };
    for (int i = 0; i < 9; ++i) level (r[i].param, r[i].label, { 624, 353 + i * 18, 230, 18 }, 92);

    stage.mayPlace = [this]
    {
        if (filled[(size_t) stage.selected]) return true;
        msg = "Sound " + juce::String (stage.selected + 1) + " is empty: load one first, or select a row that has a sound"; msgTicks = 40;
        return false;
    };

    playButton = key ("AUDITION", { 20, 528, 128, 36 }, [this] { typed.sendCommand (cmdPlay); }, "Play the bed on the track (again to stop).");
    key ("SCATTER", { 156, 528, 112, 36 }, [this] { typed.setParamFromUi (pSeed, (float) juce::Random::getSystemRandom().nextInt (1000)); }, "Roll a new sky (a new Seed). The same seed always makes the same sky.");
    number (pSeed, "Seed", { 278, 528, 108, 36 }, 34);
    flip ("LOOP", pLoop, { 394, 528, 74, 36 });
    clearStars = key ("CLEAR STARS", { 476, 528, 128, 36 }, [this] { typed.sendCommand (cmdClearStars); }, "Remove the stars you placed yourself. The scattered ones stay.");

    chip.readyText = "DRAG THE BED";
    chip.busyText = "RENDERING THE BED...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return any() && set.busy(); };   // idle with no recordings: not "rendering"
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag the files into your DAW or game project: the whole bed, once per variation. With LOOP on they loop without a seam. Stereo files. Right-click to save a copy.");
    setDragSet (chip);
    at (chip, { 614, 528, 246, 36 });

    setting (pAuto, "Play with song");
    setting (pDry, "Dry");
    setting (pCeiling, "Ceiling");
    outputSettings();
    finish();
}

//==============================================================================
int StarchaserEditor::rowAt (int y) const
{
    const int i = (y - kRowY) / kRowH;
    return y >= kRowY && i < kSlots ? i : stage.selected;
}

void StarchaserEditor::filesDropped (const juce::StringArray& files, int, int y)
{
    int slot = rowAt (y);
    dropRow = -1;
    std::vector<std::pair<int, juce::File>> list;
    for (auto& f : files) if (slot < kSlots && sk::render::isAudioFile (f)) list.push_back ({ slot++, juce::File (f) });
    if (! list.empty()) loadFiles (list);
    showRows();
}

void StarchaserEditor::loadFiles (const std::vector<std::pair<int, juce::File>>& files)
{
    // every file of the drop is decoded first and the memory changes once (loading them one by one would keep only the last)
    std::vector<sk::render::SlotLoad> loads;
    juce::StringArray names;
    juce::String err;
    for (auto& sf : files)
    {
        std::vector<float> fa, fm;
        if (! sk::render::loadPacked (sf.second, Dsp::kMaxSeconds, fa, fm, err)) continue;
        const double rate = fm.size() >= 4 ? (double) fm[0] : 48000.0;
        seconds[(size_t) sf.first] = (double) fa.size() / rate;
        names.add (sf.second.getFileNameWithoutExtension());
        setName (sf.first, names[names.size() - 1]);
        loads.push_back ({ sf.first, std::move (fa), rate, fm.size() >= 4 ? fm[3] : 1.0f });
    }
    if (! loads.empty())
    {
        sk::render::setMemorySlots (typed, loads);
        stage.selected = loads[0].slot;
        msg = loads.size() == 1 ? "Sound " + juce::String (loads[0].slot + 1) + ": " + names[0] : juce::String ((int) loads.size()) + " sounds loaded";
    }
    else msg = err;
    msgTicks = 30;
}

void StarchaserEditor::browse (int slot)
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a sound (or several: they fill the rows from this one)", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
        [safe = juce::Component::SafePointer<StarchaserEditor> (this), slot] (const juce::FileChooser& fc)
        {
            if (safe == nullptr) return;
            std::vector<std::pair<int, juce::File>> list;
            int s = slot;
            for (auto& f : fc.getResults()) if (s < kSlots) list.push_back ({ s++, f });
            if (! list.empty()) safe->loadFiles (list);
        });
}

void StarchaserEditor::clearOrBack (int slot)
{
    auto& k = cleared[(size_t) slot];
    if (! filled[(size_t) slot])
    {
        if (k.audio.empty()) return;
        seconds[(size_t) slot] = (double) k.audio.size() / k.rate;
        if (k.name.isNotEmpty()) setName (slot, k.name);
        sk::render::setMemorySlots (typed, { { slot, k.audio, k.rate, k.peak } });
        k = {};
        return;
    }
    std::vector<float> a, m;
    if (typed.readMemory (a, m) && m.size() >= 2)
    {
        size_t off = 0;
        for (int s = 0; s < (int) m[1] && (size_t) (2 + s * 3 + 2) < m.size(); ++s)
        {
            const size_t len = (size_t) juce::jmax (0, (int) m[(size_t) (2 + s * 3)]);
            if (off + len > a.size()) break;
            if (s == slot) { k.audio.assign (a.begin() + (long) off, a.begin() + (long) (off + len)); k.rate = (double) m[0]; k.peak = m[(size_t) (3 + s * 3)]; k.name = nameOf (slot); }
            off += len;
        }
    }
    sk::render::setMemorySlot (typed, slot, {}, 48000.0, 0.0f);
}

// A name is kept in the session with the length of its sound: if the sound has changed since (recorded with the window closed), it is not shown.
void StarchaserEditor::setName (int slot, const juce::String& n)
{
    typed.state->state.setProperty ("soundName" + juce::String (slot + 1), n, nullptr);
    typed.state->state.setProperty ("soundSecs" + juce::String (slot + 1), seconds[(size_t) slot], nullptr);
}

juce::String StarchaserEditor::nameOf (int slot) const
{
    const auto n = typed.state->state.getProperty ("soundName" + juce::String (slot + 1), "").toString();
    const double secs = (double) typed.state->state.getProperty ("soundSecs" + juce::String (slot + 1), 0.0);
    return n.isNotEmpty() && std::abs (secs - seconds[(size_t) slot]) < 0.01 ? n : "Recording " + juce::String (seconds[(size_t) slot], 1) + " s";
}

void StarchaserEditor::refreshSounds()
{
    std::vector<float> a, m;
    filled.fill (false);
    seconds.fill (0.0);
    if (typed.readMemory (a, m) && m.size() >= 2)
    {
        size_t off = 0;
        for (int s = 0; s < (int) m[1] && s < kSlots && (size_t) (2 + s * 3 + 2) < m.size(); ++s)
        {
            const int len = (int) m[(size_t) (2 + s * 3)];
            auto& peaks = rows[(size_t) s]->peaks;
            if (len > 0 && off + (size_t) len <= a.size())
            {
                filled[(size_t) s] = true;
                seconds[(size_t) s] = (double) len / juce::jmax (1000.0, (double) m[0]);
                float top = 1.0e-6f;
                const int n = (int) peaks.size();
                for (int b = 0; b < n; ++b)
                {
                    const int i0 = (int) ((juce::int64) b * len / n), i1 = juce::jmax (i0 + 1, (int) ((juce::int64) (b + 1) * len / n));
                    float mx = 0.0f; for (int i = i0; i < i1 && i < len; ++i) mx = juce::jmax (mx, std::abs (a[off + (size_t) i]));
                    peaks[(size_t) b] = mx; top = juce::jmax (top, mx);
                }
                for (auto& v : peaks) v /= top;
            }
            off += (size_t) juce::jmax (0, len);
        }
    }
    for (auto& r : rows) r->repaint();
}

void StarchaserEditor::showRows()
{
    const auto& v = stage.view;
    for (int i = 0; i < kSlots; ++i)
    {
        StarRow::State s;
        s.filled = filled[(size_t) i];
        if (s.filled) s.name = nameOf (i);
        s.selected = i == stage.selected; s.dropHere = i == dropRow; s.canUndo = ! cleared[(size_t) i].audio.empty();
        if (stage.haveView) { s.arm = v.armed == i ? (v.recording ? 2 : 1) : 0; s.level = juce::jlimit (0.0f, 1.0f, v.slotLevel[(size_t) i] * 2.5f); }
        rows[(size_t) i]->show (s);
    }
}

void StarchaserEditor::footer (juce::String& left, juce::String& right)
{
    if (! stage.haveView) { left = "SKY"; right = "HOUR"; return; }
    const auto& v = stage.view;
    left = "STARS " + juce::String (v.nEvents) + "   MINE " + juce::String (v.nStars);
    const int hh = (int) v.hour, mm = (int) ((v.hour - (float) hh) * 60.0f);
    right = "HOUR " + juce::String (hh).paddedLeft ('0', 2) + ":" + juce::String (mm).paddedLeft ('0', 2);
}

void StarchaserEditor::follow()
{
    if (stage.haveView)
    {
        const auto& v = stage.view;
        const bool changed = v.memVersion != lastMem;
        if (changed) { lastMem = v.memVersion; refreshSounds(); }
        if (lastCaptures >= 0 && v.captures != lastCaptures) setName (lastArmed, "Recorded " + juce::String (seconds[(size_t) lastArmed], 1) + " s");
        lastCaptures = v.captures;
        if (v.armed >= 0) lastArmed = juce::jmin (kSlots - 1, v.armed);
        set.poll (changed, any());
        playButton->setToggleState (v.playing, juce::dontSendNotification);
        words (playButton, v.playing ? "STOP" : "AUDITION");
        sk::rite::wide::setEnabledLook (*clearStars, v.nStars > 0);
    }
    for (int i = 0; i < kSlots; ++i) { const float h = typed.getParam (pHabit0 + i); if (h != lastHabit[(size_t) i]) { lastHabit[(size_t) i] = h; rows[(size_t) i]->repaint(); } }
    showRows();
    if (msgTicks > 0) --msgTicks;
}

void StarchaserEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    if (! any()) { s = "drop recordings on the rows, or press ARM and play one on the track"; return; }
    s = "Sound " + juce::String (stage.selected + 1) + ": " + juce::String (kHabitHint[juce::jlimit (0, 9, juce::roundToInt (typed.getParam (pHabit0 + stage.selected)))]) + "   .   "
        + (set.busy() ? "rendering the bed..." : "click the sky to place a star");
}
