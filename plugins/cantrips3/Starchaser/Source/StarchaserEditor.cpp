#include "StarchaserEditor.h"
#include <algorithm>
#include <cmath>

using namespace stc;

namespace
{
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
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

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
        "Load recordings: drop sound files on the eight tiles (several files at once fill the tiles from the one you drop on), or click a tile, press ARM INPUT and play the sound on the track. Right-click a tile to clear it. A bird, a drip, a creak, a distant bell: anything short.\n\n"
        "Each sound has a Habit (when in the day it likes to happen: dawn, midday, dusk, night...), a Rate (how many times a minute at its busiest hour) and a Level. Click a tile to see them under it. The bed is Day Length seconds long and lays Span hours, from Start Hour, over that time: a whole day in two minutes, or one dawn chorus in a few. The dashed arc is the sun.\n\n"
        "Every star in the sky is one play of one recording. Colour is the sound, height is its pitch, size is its level. Click the empty sky to place a star of your own with the selected sound at that time and pitch; right-click a star to remove it. Flurries make a few more of a sound close together, drifting across the stereo field. Spacing keeps one sound from repeating like a machine. Distance makes some of the sounds far away: quieter, darker, more in the room.\n\n"
        "SCATTER rolls a new sky (a new Seed); the same seed always makes the same sky. AUDITION plays the bed on the track. With Loop on, the bed has no seam, and the files you drag out loop: sounds that ring past the end carry over to the start. Play With Song starts it with the transport. Dry keeps the track's own sound (100 leaves it as it is).";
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

void StarchaserStage::filesDropped (const juce::StringArray& files, int x, int y)
{
    dropping = false;
    int slot = tileAt ({ (float) x, (float) y });
    if (slot < 0) slot = selected;
    std::vector<std::pair<int, juce::File>> list;
    for (auto& f : files)
    {
        if (! sk::render::isAudioFile (f)) continue;
        if (slot >= kSlots) break;
        list.push_back ({ slot++, juce::File (f) });
    }
    if (! list.empty() && onFiles) onFiles (list);
}

float StarchaserStage::pitchRange() const { return juce::jlimit (4.0f, 12.0f, param (pSpread) * 2.2f); }

void StarchaserStage::setBar (juce::Point<float> p)
{
    if (drag == 1)
    {
        const auto r = rateRect();
        const float u = juce::jlimit (0.0f, 1.0f, (p.x - r.getX()) / r.getWidth());
        dragSet (std::round (60.0f * u * u * 10.0f) * 0.1f);
    }
    else if (drag == 2)
    {
        const auto r = levelRect();
        const float u = juce::jlimit (0.0f, 1.0f, (p.x - r.getX()) / r.getWidth());
        dragSet (std::round ((-24.0f + 36.0f * u) * 10.0f) * 0.1f);
    }
}

void StarchaserStage::stageDown (juce::Point<float> p, const juce::MouseEvent& e)
{
    const int t = tileAt (p);
    if (t >= 0)
    {
        selected = t;
        if (e.mods.isPopupMenu()) sk::render::setMemorySlot (typed, t, {}, 48000.0, 0.0f);   // right-click: clear it
        return;
    }
    if (habitRect().contains (p))
    {
        const int h = juce::roundToInt (param (pHabit0 + selected)), step = e.mods.isPopupMenu() ? 9 : 1;
        setParam (pHabit0 + selected, (float) ((h + step) % 10));
        return;
    }
    if (rateRect().contains (p)) { drag = 1; dragBegin (pRate0 + selected); setBar (p); return; }
    if (levelRect().contains (p)) { drag = 2; dragBegin (pLvl0 + selected); setBar (p); return; }
    const auto sky = skyRect();
    if (sky.contains (p))
    {
        const float x0 = sky.getX() + 12.0f, w = sky.getWidth() - 24.0f, yTop = sky.getY() + 12.0f, h = sky.getHeight() - 40.0f;
        const float a = juce::jlimit (0.0f, 1.0f, (p.x - x0) / w), pr = pitchRange();
        const float st = juce::jlimit (-24.0f, 24.0f, (0.5f - (p.y - yTop) / h) * 2.0f * pr);
        if (e.mods.isPopupMenu()) typed.postEvent (evRemoveStar, a, 0.04f, st);
        else typed.postEvent (evAddStar, a, (float) selected, st);
    }
}

void StarchaserStage::stageDrag (juce::Point<float> p, const juce::MouseEvent&) { if (drag) setBar (p); }

void StarchaserStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
}

void StarchaserStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = sk::rite::cardOrPal();
    const auto sky = skyRect();
    const double t = juce::Time::getMillisecondCounterHiRes() * 0.001;

    // the sky
    g.setGradientFill (juce::ColourGradient (P.panel.brighter (0.08f), sky.getX(), sky.getY(), P.bg, sky.getX(), sky.getBottom(), false));
    g.fillRoundedRectangle (sky, 5.0f);
    g.setColour (P.line.withAlpha (0.8f)); g.drawRoundedRectangle (sky, 5.0f, 1.0f);
    // faint dust (fixed, from a tiny hash)
    for (int i = 0; i < 70; ++i)
    {
        const unsigned h = (unsigned) i * 2654435761u + 7u;
        const float x = sky.getX() + 4.0f + (float) ((h >> 3) % 476), y = sky.getY() + 4.0f + (float) ((h >> 14) % 190);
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
            g.drawText ("NO SOUNDS YET: DROP RECORDINGS ON THE TILES", sky.reduced (20.0f), juce::Justification::centred, false);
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

    // the eight tiles
    for (int i = 0; i < kSlots; ++i)
    {
        const auto r = tileRect (i);
        const bool sel = i == selected, armed = haveView && view.armed == i;
        const auto col = slotColour (i);
        const float lvl = haveView ? juce::jlimit (0.0f, 1.0f, view.slotLevel[(size_t) i] * 2.5f) : 0.0f;
        g.setColour (P.panel.withAlpha (0.95f)); g.fillRoundedRectangle (r, 3.0f);
        if (lvl > 0.02f) { g.setColour (col.withAlpha (0.35f * lvl)); g.fillRoundedRectangle (r, 3.0f); }
        g.setColour (armed ? juce::Colour (0xffe35a5a) : (sel ? col : P.line)); g.drawRoundedRectangle (r, 3.0f, sel || armed ? 1.8f : 1.0f);
        if (filled[(size_t) i])
        {
            juce::Path wv; const float mid = r.getY() + 22.0f;
            for (int k = 0; k < 40; ++k) { const float a = peaks[(size_t) i][(size_t) k] * 15.0f, x = r.getX() + 3.0f + (float) k * (r.getWidth() - 6.0f) / 40.0f; wv.addRectangle (x, mid - a, 0.9f, 2.0f * a + 0.6f); }
            g.setColour (col.withAlpha (0.9f)); g.fillPath (wv);
        }
        else { g.setColour (P.dim.withAlpha (0.5f)); g.setFont (cinzel (8.0f)); g.drawText ("drop", r.withHeight (38.0f), juce::Justification::centred, false); }
        g.setColour (col); g.fillEllipse (r.getX() + 4.0f, r.getBottom() - 13.0f, 4.0f, 4.0f);
        g.setColour (sel ? P.ink : P.dim); g.setFont (cinzel (7.5f).withExtraKerningFactor (0.06f));
        g.drawText (juce::String (kHabitShort[juce::jlimit (0, 9, juce::roundToInt (param (pHabit0 + i)))]).toUpperCase(), r.withTrimmedTop (r.getHeight() - 15.0f).withTrimmedLeft (8.0f), juce::Justification::centred, false);
    }

    // the selected sound: Habit, Rate, Level
    {
        const auto col = slotColour (selected);
        auto pill = [&] (juce::Rectangle<float> r, const juce::String& text)
        {
            g.setColour (P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 3.0f);
            g.setColour (col.withAlpha (0.7f)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
            g.setColour (P.ink); g.setFont (cinzel (8.5f).withExtraKerningFactor (0.1f));
            g.drawText (text.toUpperCase(), r, juce::Justification::centred, false);
        };
        pill (habitRect(), juce::String (kHabitNames[juce::jlimit (0, 9, juce::roundToInt (param (pHabit0 + selected)))]));
        auto bar = [&] (juce::Rectangle<float> r, float u, const juce::String& text)
        {
            g.setColour (P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 3.0f);
            g.setColour (col.withAlpha (0.35f)); g.fillRoundedRectangle (r.withWidth (juce::jmax (3.0f, r.getWidth() * juce::jlimit (0.0f, 1.0f, u))), 3.0f);
            g.setColour (col.withAlpha (0.7f)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
            g.setColour (P.ink); g.setFont (cinzel (8.5f).withExtraKerningFactor (0.1f));
            g.drawText (text.toUpperCase(), r, juce::Justification::centred, false);
        };
        const float rate = param (pRate0 + selected), lvl = param (pLvl0 + selected);
        bar (rateRect(), std::sqrt (rate / 60.0f), "Rate " + juce::String (rate, 1) + " /min");
        bar (levelRect(), (lvl + 24.0f) / 36.0f, "Level " + juce::String (lvl, 1) + " dB");
    }
    juce::ignoreUnused (t);

    if (dropping)
    {
        g.setColour (P.accent.withAlpha (0.14f)); g.fillRect (12.0f, 8.0f, 496.0f, 330.0f);
        g.setColour (P.accent); g.drawRect (12.0f, 8.0f, 496.0f, 330.0f, 2.0f);
    }
}

//==============================================================================
StarchaserEditor::StarchaserEditor (StarchaserProcessor& p)
    : Editor (p, { "Starchaser", kAbout, drawMark }), typed (p), stage (p),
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
    setStage (stage);
    sk::rite::dialsOnCard() = true;
    enableLightMode (starchaserPalette);   // the Light mode row, first in the settings

    auto place = [this] (int param, const char* label, float cx, float cy) { auto* n = node (param, label, 0.0f); n->setBounds ((int) (20.0f + cx - 42.0f), (int) (70.0f + cy - 42.0f), 84, 84); };
    place (pLength,  "Day Length", 70.0f,  372.0f);
    place (pDensity, "Density",    165.0f, 372.0f);
    place (pClump,   "Flurries",   260.0f, 372.0f);
    place (pSpread,  "Pitch Spread", 355.0f, 372.0f);
    place (pDepth,   "Distance",   450.0f, 372.0f);

    armButton = button ("ARM INPUT", [this] { typed.sendCommand (stage.selected); });
    armButton->setTooltip ("Click a tile, press this, then play the sound on the track: it is kept in that tile. Press again to cancel. (Or drop files on the tiles.)");
    playButton = button ("AUDITION", [this] { typed.sendCommand (cmdPlay); });
    playButton->setTooltip ("Play the bed on the track (again to stop).");
    button ("SCATTER", [this]
    {
        // a new sky: the next seed that is not this one
        juce::Random r;
        const float s = (float) r.nextInt (1000);
        if (auto* prm = typed.state->getParameter (typed.info (pSeed).id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (s)); prm->endChangeGesture(); }
    })->setTooltip ("Roll a new sky (a new Seed). The same seed always makes the same sky.");

    chip.readyText = "DRAG THE BED";
    chip.busyText = "RENDERING THE BED...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { for (bool f : stage.filled) if (f) return set.busy(); return false; };   // idle with no recordings: not "rendering"
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag the files into your DAW or game project: the whole bed, once per variation (Variations, in the gear). With Loop on they loop without a seam. Stereo files. Right-click to save a copy.");
    setDragSet (chip);

    stage.onFiles = [this] (const std::vector<std::pair<int, juce::File>>& files)
    {
        // every file of the drop is decoded first and the memory changes once (loading them one by one would keep only the last)
        std::vector<sk::render::SlotLoad> loads;
        juce::String err, last;
        for (auto& sf : files)
        {
            std::vector<float> fa, fm;
            if (! sk::render::loadPacked (sf.second, Dsp::kMaxSeconds, fa, fm, err)) continue;
            loads.push_back ({ sf.first, std::move (fa), fm.size() >= 4 ? (double) fm[0] : 48000.0, fm.size() >= 4 ? fm[3] : 1.0f });
            last = sf.second.getFileNameWithoutExtension();
        }
        if (! loads.empty())
        {
            sk::render::setMemorySlots (typed, loads);
            msg = loads.size() == 1 ? "Tile " + juce::String (loads[0].slot + 1) + ": " + last : juce::String ((int) loads.size()) + " sounds loaded";
        }
        else msg = err;
        msgTicks = 30;
    };

    setting (pStart, "Start hour");
    setting (pSpan, "Span");
    setting (pGap, "Spacing");
    setting (pVary, "Level variation");
    setting (pWidth, "Width");
    setting (pRoom, "Room");
    setting (pLoop, "Loop");
    setting (pSeed, "Seed");
    setting (pVariations, "Variations");
    setting (pAuto, "Play with song");
    setting (pDry, "Dry");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    settingButton ("CLEAR MY STARS", [this] { typed.sendCommand (cmdClearStars); });
    settingsPage();
    outputSettings();
}

void StarchaserEditor::refreshPeaks()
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

void StarchaserEditor::footer (juce::String& left, juce::String& right)
{
    if (! stage.haveView) { left = "SKY"; right = "HOUR"; return; }
    const auto& v = stage.view;
    left = "STARS " + juce::String (v.nEvents) + "   MINE " + juce::String (v.nStars);
    const int hh = (int) v.hour, mm = (int) ((v.hour - (float) hh) * 60.0f);
    right = "HOUR " + juce::String (hh).paddedLeft ('0', 2) + ":" + juce::String (mm).paddedLeft ('0', 2);
}

void StarchaserEditor::tick()
{
    if (stage.haveView)
    {
        const auto& v = stage.view;
        bool any = false; for (bool f : stage.filled) any = any || f;
        if (v.memVersion != lastMem) { lastMem = v.memVersion; refreshPeaks(); any = false; for (bool f : stage.filled) any = any || f; set.poll (true, any); }
        else set.poll (false, any);
        armButton->setToggleState (v.armed >= 0, juce::dontSendNotification);
        armButton->setButtonText (v.recording ? "RECORDING" : (v.armed >= 0 ? "ARMED..." : "ARM INPUT"));
        playButton->setToggleState (v.playing, juce::dontSendNotification);
    }
    if (msgTicks > 0) --msgTicks;
}

void StarchaserEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    int n = 0; for (bool f : stage.filled) if (f) ++n;
    if (n == 0) { s = "drop recordings on the tiles, or click a tile and ARM INPUT"; return; }
    s = "Tile " + juce::String (stage.selected + 1) + ": " + juce::String (kHabitHint[juce::jlimit (0, 9, juce::roundToInt (typed.getParam (pHabit0 + stage.selected)))]) + "   .   "
        + (set.busy() ? "rendering the bed..." : "click the sky to place a star");
}
