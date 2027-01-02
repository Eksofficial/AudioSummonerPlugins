#include "HorizonEditor.h"
#include <algorithm>
#include <cmath>
#include <tuple>

using namespace hzn;
using sk::rite::kPi;

namespace
{
    void horizonPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff050505);
        P.panel = juce::Colour (0xff0d0d0d);
        P.line = juce::Colour (0xff3c3c3c);
        P.ink = juce::Colour (0xfff2f2f2);
        P.dim = juce::Colour (0xff8c8c8c);
        P.accent = juce::Colour (0xffe8e8e8);
        P.accent2 = juce::Colour (0xffbcbcbc);
        P.glow = juce::Colour (0xffffffff);
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

    // the mark beside the title: a ring with a flat disc through it
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        const auto m = r.getCentre();
        g.drawEllipse (m.x - 5.0f, m.y - 5.0f, 10.0f, 10.0f, 1.3f);
        g.drawEllipse (m.x - 9.0f, m.y - 2.0f, 18.0f, 4.0f, 1.0f);
    }

    unsigned hash (unsigned x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
    float hash01 (unsigned x) { return (float) (hash (x) & 0xffffff) / 16777216.0f; }

    const char* const kAbout =
        "Horizon drops a sound into a black hole: the track as it plays, or a sound you keep.\n\n"
        "LIVE: click the plate, press LET IT FALL, automate Fall or play a MIDI note (switch MIDI Notes Start It on first). The track goes on, slower and slower, with no delay, and comes back at the horizon over the last echo. Click again and it comes back at once. Fall Length is the Fall Time dial, or beats of your song: then it lands on the beat. Track Returns chooses when the track is heard again.\n\n"
        "SOUND: press ARM INPUT and play your sound once (or drop a file on the plate). AUDITION plays its fall on the track. Drag the takes out: the full take, the fall only and the last echo only. A game cannot know when a fall ends, so it can use the two halves apart.\n\n"
        "Pull is how hard time dilates: the last moments stretch across seconds. Redshift decides whether the pitch falls with the slowing (100: a tape stopping) or holds (0: the sound smears and hangs). As it falls the highs close (Darkness) and four things grow: Lensing, echoes that bend and darken and ring on as the last echo; the Disc, small grains of the sound orbiting the speakers; Decay, an erosion that eats it; and the Tidal Sub, a low rumble. A short sound repeats while it falls (switch Repeat While Falling off to play it once).\n\n"
        "The rest is under the gear. For short cuts with ten different endings, see Forsaken.";
}

juce::AudioProcessorEditor* HorizonTraits::createEditor (sk::SkProcessorBase& p)
{
    horizonPalette();
    return sk::rite::makeEditor<HorizonEditor> (static_cast<HorizonProcessor&> (p));
}

//==============================================================================
HorizonStage::HorizonStage (HorizonProcessor& p) : Stage (p), typed (p) {}

void HorizonStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

void HorizonStage::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < 2; ++i) if (tab (i).contains (e.position)) { live = i == 1; if (onTab) onTab(); repaint(); return; }
    if (live && ! e.mods.isPopupMenu() && kPlate.contains (e.position)) typed.sendCommand (cmdFall);
}

void HorizonStage::mouseMove (const juce::MouseEvent& e)
{
    overTab = -1;
    for (int i = 0; i < 2; ++i) if (tab (i).contains (e.position)) overTab = i;
    setMouseCursor (overTab >= 0 || (live && kPlate.contains (e.position)) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

juce::String HorizonStage::getTooltip()
{
    if (overTab == 0) return "Your own sound: arm or drop one, hear it fall and drag out the takes.";
    if (overTab == 1) return "The track as it plays: let it fall, and it comes back.";
    if (live) return "Click to let the track fall. Click again and it comes back at once.";
    return "Drop a sound here to fall with it.";
}

// is anything coming into the track (the last quarter of a second)?
bool HorizonStage::passing() const
{
    for (int i = 0; i < 25; i += 2) if (typed.envAgo (10.0f * (float) i, false) > 0.002f) return true;
    return false;
}

void HorizonStage::update (float dt)
{
    if (typed.copyView (view)) haveView = true;
    const bool playing = haveView && (live ? view.sounding : view.playing);
    const float u = ! playing ? 0.0f : live ? view.liveU : view.u;
    levelSm += ((haveView ? view.level : 0.0f) - levelSm) * 0.3f;
    uSm += (u - uSm) * 0.4f;
    rateSm += ((! playing ? 1.0f : live ? view.liveRate : view.rate) - rateSm) * 0.3f;
    erodeSm += ((! playing ? param (pDecay) * 0.01f * 0.35f : live ? view.liveErode : view.erode) - erodeSm) * 0.2f;
    // the disc turns at a calm pace for the eye (the real orbit can be several turns a second)
    const float om = 0.10f + (param (pOrbit) - 0.12f) * uSm * uSm;
    phase += (double) dt * sk::rite::kPi * 2.0 * (double) om * 0.3;
}

void HorizonStage::drawHole (juce::Graphics& g, juce::Rectangle<float> plate, float u, float erode, float lvl)
{
    using namespace sk::rite;
    const float cx = plate.getCentreX(), cy = plate.getCentreY() + 4.0f;
    const float rh = 26.0f + 18.0f * u;
    const unsigned bucket = (unsigned) (juce::Time::getMillisecondCounterHiRes() * 0.008);   // the holes in the picture flicker about 8 times a second

    g.saveState();
    g.reduceClipRegion (plate.reduced (1.0f).toNearestInt());

    // dust
    for (int i = 0; i < 90; ++i)
    {
        const float x = plate.getX() + 6.0f + hash01 ((unsigned) i * 3u + 1u) * (plate.getWidth() - 12.0f), y = plate.getY() + 6.0f + hash01 ((unsigned) i * 3u + 2u) * (plate.getHeight() - 12.0f);
        const float a = 0.10f + 0.35f * hash01 ((unsigned) i * 3u + 3u);
        g.setColour (juce::Colours::white.withAlpha (a)); g.fillRect (x, y, 1.0f, 1.0f);
    }
    glow (g, { cx, cy }, rh * 3.2f, juce::Colours::white, 0.05f + 0.10f * lvl);

    auto ring = [&] (float rx, float ry, int k, bool upper, float baseA, float width)
    {
        const int N = 96;
        for (int i = 0; i < N; ++i)
        {
            const float a0 = (float) i / (float) N * 2.0f * kPi, a1 = (float) (i + 1) / (float) N * 2.0f * kPi;
            const bool isUpper = std::sin (a0 + 0.5f * (a1 - a0)) < 0.0f;
            if (isUpper != upper) continue;
            // the holes: bigger chunks of the streaks vanish as the sound erodes
            const unsigned chunk = (unsigned) i / 4u;
            if (hash01 (chunk * 977u + (unsigned) k * 131u + bucket * 7919u) < erode * 0.8f) continue;
            const float beam = 0.55f + 0.45f * std::cos (a0 - (float) phase * (1.0f + 0.12f * (float) k));
            g.setColour (juce::Colours::white.withAlpha (baseA * beam));
            g.drawLine (cx + rx * std::cos (a0), cy + ry * std::sin (a0), cx + rx * std::cos (a1), cy + ry * std::sin (a1), width);
        }
    };

    // the light of the back of the disc, bent over and under the hole
    for (int k = 0; k < 5; ++k)
    {
        const float r = rh * (1.45f + 0.28f * (float) k);
        ring (r, r * 0.92f, 20 + k, true, 0.75f - 0.12f * (float) k, 1.0f);
        ring (r, r * 0.92f, 30 + k, false, 0.55f - 0.10f * (float) k, 0.9f);
    }
    // the disc seen edge-on: its far half is behind the hole, its near half crosses in front
    for (int k = 0; k < 14; ++k)
    {
        const float rx = rh * (1.5f + 0.34f * (float) k) + 8.0f * (float) std::sin ((float) phase * 0.5f + (float) k), ry = rx * (0.085f + 0.004f * (float) k);
        ring (rx, ry, k, true, 0.5f, 0.9f);
    }
    // the hole
    g.setColour (juce::Colours::black); g.fillEllipse (cx - rh, cy - rh, rh * 2.0f, rh * 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.92f)); g.drawEllipse (cx - rh - 1.2f, cy - rh - 1.2f, rh * 2.0f + 2.4f, rh * 2.0f + 2.4f, 1.6f);
    g.setColour (juce::Colours::white.withAlpha (0.25f)); g.drawEllipse (cx - rh - 4.0f, cy - rh - 4.0f, rh * 2.0f + 8.0f, rh * 2.0f + 8.0f, 1.0f);
    for (int k = 0; k < 14; ++k)
    {
        const float rx = rh * (1.5f + 0.34f * (float) k) + 8.0f * (float) std::sin ((float) phase * 0.5f + (float) k), ry = rx * (0.085f + 0.004f * (float) k);
        ring (rx, ry, k + 50, false, 0.95f - 0.045f * (float) k, 1.1f);
    }
    g.restoreState();
}

// LIVE: the passing sound runs into the hole; while it falls, time bunches up in front of it
void HorizonStage::drawPassing (juce::Graphics& g, juce::Rectangle<float> plate, float u)
{
    const float cx = plate.getCentreX(), cy = plate.getCentreY() + 4.0f, rh = 26.0f + 18.0f * u, x1 = cx - rh - 5.0f, x0 = plate.getX() + 4.0f;
    const int n = 118;
    for (int i = 0; i < n; ++i)
    {
        const float a = (float) i / (float) n, x = x1 - std::pow (1.0f - a, 1.0f + 2.0f * u) * (x1 - x0);   // 0: just arrived, 1: at the hole
        const float v = juce::jmin (1.0f, std::pow (typed.envAgo (2400.0f * a, false), 0.65f));
        if (v < 0.02f) continue;
        const float h = 1.5f + 84.0f * v * (1.0f - 0.55f * a * a);
        g.setColour (juce::Colours::white.withAlpha (view.cut ? 0.25f + 0.6f * a : 0.7f));
        g.fillRect (x, cy - h * 0.5f, 1.7f, h);
    }
}

void HorizonStage::drawWord (juce::Graphics& g, juce::Rectangle<float> r, float erode)
{
    using namespace sk::rite;
    const juce::String word = "HORIZON";
    const auto font = cinzel (46.0f).withExtraKerningFactor (0.04f);
    g.setFont (font);
    const unsigned bucket = (unsigned) (juce::Time::getMillisecondCounterHiRes() * 0.008);
    float x = r.getX();
    const int n = word.length();
    for (int i = 0; i < n; ++i)
    {
        const juce::String ch = word.substring (i, i + 1);
        const float w = font.getStringWidthFloat (ch);
        const float local = erode * std::pow ((float) i / (float) juce::jmax (1, n - 1), 1.3f) * 1.25f;   // the right-hand letters go first
        const int slices = 11;
        for (int s = 0; s < slices; ++s)
        {
            const float sh = r.getHeight() / (float) slices, sy = r.getY() + sh * (float) s;
            const unsigned key = (unsigned) (i * 53 + s) * 2654435761u + bucket * 40503u;
            float dx = 0.0f;
            if (hash01 (key) < local * 0.9f) dx = (hash01 (key + 17u) - 0.5f) * 26.0f * local;
            const bool gone = hash01 (key + 91u) < local * local * 0.55f;
            if (gone) continue;
            g.saveState();
            g.reduceClipRegion (juce::Rectangle<float> (x - 6.0f, sy, w + 12.0f, sh + 0.5f).toNearestInt());
            g.setColour (sk::lightmode::on() ? pal().ink.withAlpha (0.94f) : juce::Colours::white.withAlpha (0.94f));   // (the word sits on the paper in light mode)
            g.drawText (ch, juce::Rectangle<float> (x + dx, r.getY(), w + 4.0f, r.getHeight()), juce::Justification::centredLeft, false);
            g.restoreState();
        }
        x += w + 2.0f;
    }
}

void HorizonStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = screenOrPal();   // (light mode: the plate is a dark screen on the paper)
    const auto& T = pal();            // (the title and the lines under the plate are on the paper)
    const auto plate = kPlate;

    g.setColour (juce::Colours::black); g.fillRect (plate);
    drawHole (g, plate, uSm, erodeSm, levelSm);
    if (live && haveView) drawPassing (g, plate, uSm);

    // the frame: fine lines with ticks at the corners, the captions of a figure
    g.setColour (juce::Colours::white.withAlpha (0.7f)); g.drawRect (plate, 1.0f);
    for (int i = 0; i < 4; ++i)
    {
        const float x = (i & 1) ? plate.getRight() : plate.getX(), y = (i & 2) ? plate.getBottom() : plate.getY();
        g.drawLine (x - 6.0f, y, x + 6.0f, y, 1.0f); g.drawLine (x, y - 6.0f, x, y + 6.0f, 1.0f);
    }
    g.setFont (mono (8.0f));
    g.setColour (P.dim);
    const bool playing = haveView && view.playing;
    const float lenS = param (pLength);
    g.drawText (live ? "FIG. 07   THE TRACK, AS IT PLAYS" : "FIG. 07   A SOUND FALLING INTO A BLACK HOLE", juce::Rectangle<float> (plate.getX() + 8.0f, plate.getY() + 5.0f, 300.0f, 10.0f), juce::Justification::centredLeft, false);
    juce::String time = "T = " + juce::String (playing && ! view.after ? view.u * lenS : (playing ? lenS : 0.0f), 1) + " / " + juce::String (lenS, 1) + " S";
    if (live)
    {
        const float secs = view.nextSeconds, beats = view.nextBeats, done = view.falling ? juce::jlimit (0.0f, 1.0f, 1.0f - view.liveLeft / juce::jmax (0.01f, secs)) : 0.0f;
        if (beats > 0.0f) time = view.falling ? "BEAT " + juce::String (done * beats, 1) + " / " + juce::String (beats, 0) : juce::String (beats, 0) + " BEATS = " + juce::String (secs, 1) + " S";
        else time = "T = " + juce::String (done * secs, 1) + " / " + juce::String (secs, 1) + " S";
    }
    g.drawText (time, juce::Rectangle<float> (plate.getRight() - 160.0f, plate.getY() + 5.0f, 152.0f, 10.0f), juce::Justification::centredRight, false);
    g.drawText ("RATE " + juce::String (rateSm, 2) + "   CLOCK STOPS AT 0", juce::Rectangle<float> (plate.getX() + 8.0f, plate.getBottom() - 15.0f, 220.0f, 10.0f), juce::Justification::centredLeft, false);
    juce::String state = playing ? (view.after ? "THE LAST ECHO" : "FALLING") : (haveView && view.hasSound ? "READY" : "ARM INPUT OR DROP A SOUND");
    if (live)
        state = view.falling ? "FALLING: CLICK TO COME BACK" : view.cut ? (juce::roundToInt (param (pBack)) == bNextSound ? "GONE UNTIL THE NEXT SOUND" : "GONE UNTIL YOU LET GO")
              : passing() ? (view.sounding ? "BACK, OVER THE LAST ECHO" : "PASSING: CLICK TO LET IT FALL") : (view.sounding ? "THE LAST ECHO" : "NOTHING IS PASSING");
    else if (haveView && view.recording) state = "RECORDING";
    else if (haveView && view.armed) state = "ARMED: PLAY SOMETHING";
    g.drawText (state, juce::Rectangle<float> (plate.getRight() - 230.0f, plate.getBottom() - 15.0f, 222.0f, 10.0f), juce::Justification::centredRight, false);

    // the audio columns along the foot of the plate
    if (haveView && ! live)
    {
        const int n = (int) view.hist.size();
        for (int i = 0; i < n; ++i)
        {
            const float x = plate.getX() + 140.0f + 196.0f * (float) i / (float) n, v = view.hist[(size_t) i];
            if (v > 0.01f) { g.setColour (juce::Colours::white.withAlpha (0.25f + 0.5f * v)); g.fillRect (x, plate.getBottom() - 6.0f - 10.0f * std::sqrt (v), 1.6f, 1.0f + 10.0f * std::sqrt (v)); }
        }
    }

    // the word, eaten
    drawWord (g, juce::Rectangle<float> (30.0f, 232.0f, 380.0f, 60.0f), erodeSm);
    g.setColour (T.dim); g.setFont (cinzel (9.5f).withExtraKerningFactor (0.08f));
    g.drawFittedText ("Nothing that falls in comes back the same.", juce::Rectangle<float> (30.0f, 296.0f, 250.0f, 14.0f).toNearestInt(), juce::Justification::centredLeft, 1);
    g.setFont (mono (8.0f));
    g.drawText ("INFINITE DILATION", juce::Rectangle<float> (360.0f, 300.0f, 140.0f, 10.0f), juce::Justification::centredRight, false);
    g.setColour (T.line);
    g.drawLine (30.0f, 316.0f, 498.0f, 316.0f, 0.8f);

    // SOUND and LIVE, above the plate
    g.setFont (sk::gm::book (11.5f));
    for (int i = 0; i < 2; ++i)
    {
        const bool on = (i == 1) == live;
        sk::gm::key (g, tab (i), on, overTab == i);
        g.setColour (sk::gm::keyInk (on)); g.drawText (i == 0 ? "SOUND" : "LIVE", tab (i), juce::Justification::centred, false);
    }

    if (dropping)
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillRect (plate);
        g.setColour (P.ink); g.setFont (cinzel (13.0f).withExtraKerningFactor (0.2f));
        g.drawText ("DROP TO FALL WITH IT", plate, juce::Justification::centred, false);
    }
}

//==============================================================================
LiveKey::LiveKey (HorizonProcessor& p, int parameter, const juce::String& c) : juce::Button (c), typed (p), param (parameter), caption (c)
{
    if (param >= 0) { setTooltip (hzn::help (param)); onClick = [this] { choose(); }; }
}

void LiveKey::choose()
{
    juce::PopupMenu m;
    const int now = juce::roundToInt (typed.getParam (param)), n = param == pBack ? (int) kNumBack : 8;
    for (int i = 0; i < n; ++i) m.addItem (i + 1, param == pBack ? kBackNames[i] : kBeatNames[i], true, i == now);
    juce::Component::SafePointer<LiveKey> safe (this);
    m.setLookAndFeel (&getLookAndFeel());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()), [safe] (int k) { if (k > 0 && safe != nullptr) { safe->typed.setParamFromUi (safe->param, (float) (k - 1)); safe->repaint(); } });
}

void LiveKey::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (1.5f).withTrimmedBottom (1.5f);
    const bool on = getToggleState();
    sk::gm::key (g, r, on, over, down);
    g.setFont (sk::gm::book (13.5f)); g.setColour (sk::gm::keyInk (on));
    if (param < 0) { g.drawText (getButtonText(), r, juce::Justification::centred, false); return; }
    const int v = juce::roundToInt (typed.getParam (param));
    shown = v;
    g.drawText (param == pBack ? kBackNames[juce::jlimit (0, (int) kNumBack - 1, v)] : kBeatNames[juce::jlimit (0, 7, v)], r.withTrimmedRight (10.0f), juce::Justification::centredRight, false);
    g.setColour (sk::rite::pal().dim); g.setFont (sk::gm::italic (12.0f));
    g.drawText (caption, r.withTrimmedLeft (10.0f), juce::Justification::centredLeft, false);
}

//==============================================================================
HorizonEditor::HorizonEditor (HorizonProcessor& p)
    : Editor (p, { "Horizon", kAbout, drawMark, 0, 0, {}, {}, false, 0, "a sound falls into a black hole" }), typed (p), stage (p),
      fallKey (p, -1, "LET IT FALL"), lengthKey (p, pFallBeats, "Fall Length"), backKey (p, pBack, "Track Returns"), sound (p, Dsp::kMaxSeconds),
      set (p, "Horizon", [] (const sk::rite::TakeSet<HorizonProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<HorizonProcessor>::Out& out)
      {
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const int srcLen = juce::jmin ((int) s.meta[2], (int) s.audio.size());
          const int len = juce::jmax (1, (int) (srcLen / ratio));
          if (len < 256) return false;
          std::vector<float> src ((size_t) len);
          sk::resampleSinc (s.audio.data(), srcLen, ratio, src.data(), len);
          std::vector<float> prm (s.params.begin(), s.params.begin() + kNumParams);
          const char* const names[3] = { "full", "fall only", "last echo only (starts at the horizon)" };
          std::vector<std::vector<float>> L (3), R (3);
          float pk = 1.0e-9f;
          for (int part = 0; part < 3; ++part)
          {
              if (! hzn::renderTake (src.data(), len, s.rate, prm.data(), s.seed, part, L[(size_t) part], R[(size_t) part], &cancel)) return false;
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
    set.useLinkValues (true);   // 1.2.1: the takes render with Summoner Link's moves, as you hear them (they used the knobs alone)
    set.ignoreParams (pFall, kNumParams - 1);   // (live only)
    setStage (stage);
    enableLightMode (horizonPalette);   // the Light mode row, first in the settings

    auto place = [this] (int param, const char* label, float cx, float cy) { auto* n = node (param, label, 0.0f); n->setBounds ((int) (20.0f + cx - 42.0f), (int) ((float) stageR.getY() + cy - 42.0f), 84, 84); return n; };
    timeDial = place (pLength, "Fall Time", 70.0f, 372.0f);
    place (pPull,     "Pull",      165.0f, 372.0f);
    place (pRedshift, "Redshift",  260.0f, 372.0f);
    place (pLens,     "Lensing",   355.0f, 372.0f);
    place (pDecay,    "Decay",     450.0f, 372.0f);

    armButton = button ("ARM INPUT", [this] { typed.sendCommand (cmdArm); });
    armButton->setTooltip ("Arm, then play your sound once on the track: it is recorded and ready to fall. Click again to cancel.");
    playButton = button ("AUDITION", [this] { typed.sendCommand (cmdPlay); });
    playButton->setTooltip ("Hear the fall and the last echo on the track (again to stop).");

    chip.readyText = "DRAG THE TAKES";
    chip.busyText = "BUILDING...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return sound.hasSound() && set.busy(); };   // (idle with no sound: not "building")
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag out the full take, the fall only and the last echo only. Right-click to save a copy.");
    setDragSet (chip);

    // LIVE has a row of its own in the place of these three
    fallKey.setTooltip ("Let the track fall. While it falls: bring it back at once.");
    fallKey.onClick = [this] { typed.sendCommand (cmdFall); };
    for (auto [key, x, w] : { std::tuple<LiveKey*, int, int> { &fallKey, 0, 140 }, { &lengthKey, 148, 156 }, { &backKey, 312, 212 } })
    {
        addChildComponent (*key);
        key->setBounds (18 + x, armButton->getY(), w, 36);
    }
    claimMain (pFall); claimMain (pFallBeats); claimMain (pBack);
    stage.onTab = [this] { tabChosen = true; showTab(); };
    showTab();

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (sound.load (f, err)) { stage.live = false; showTab(); msg = "Loaded: " + f.getFileNameWithoutExtension(); playAfter = stage.haveView ? stage.view.memVersion : -2; }   // (1.2.0) plays once the new sound is in
        else msg = err;
        msgTicks = 30;
    };

    setting (pDark, "Darkness");
    setting (pDisc, "Disc");
    setting (pOrbit, "Orbit speed");
    setting (pSub, "Tidal sub");
    setting (pAfter, "Last echo");
    setting (pEchoLvl, "Last echo level");
    setting (pLoop, "Repeat while falling");
    setting (pMidi, "MIDI notes start it");
    setting (pOutput, "Output");
    settingButton ("LOAD FILE", [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) { msg = e; msgTicks = 30; } else { stage.live = false; showTab(); } }); });
    settingButton ("FORGET SOUND", [this] { sound.forget(); stage.live = true; showTab(); });
}

void HorizonEditor::showTab()
{
    const bool live = stage.live;
    armButton->setVisible (! live); playButton->setVisible (! live); chip.setVisible (! live);
    fallKey.setVisible (live); lengthKey.setVisible (live); backKey.setVisible (live);
}

void HorizonEditor::tick()
{
    if (stage.haveView)
    {
        const auto& v = stage.view;
        if (v.cut != fallKey.getToggleState()) { fallKey.setToggleState (v.cut, juce::dontSendNotification); fallKey.setButtonText (v.cut ? "COME BACK" : "LET IT FALL"); }
        lengthKey.refresh(); backKey.refresh();
        // in beats the Fall Time dial does nothing live, and shows it
        const float a = stage.live && typed.getParam (pFallBeats) > 0.5f ? 0.4f : 1.0f;
        if (timeDial->getAlpha() != a) timeDial->setAlpha (a);
        const bool changed = sound.poll (v.memVersion);
        if (changed && ! tabChosen) { stage.live = ! sound.hasSound(); showTab(); }   // (it opens on the kept sound, if there is one)
        if (lastCaptures >= 0 && v.captures != lastCaptures) { sound.captured(); stage.live = false; showTab(); }
        lastCaptures = v.captures;
        set.poll (changed, sound.hasSound());
        armButton->setToggleState (v.armed || v.recording, juce::dontSendNotification);
        armButton->setButtonText (v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT"));
        playButton->setToggleState (v.playing, juce::dontSendNotification);
        if (playAfter != -1 && v.memVersion != playAfter && ! v.playing && v.hasSound) { playAfter = -1; typed.sendCommand (cmdPlay); }
    }
    if (msgTicks > 0) --msgTicks;
}

void HorizonEditor::footer (juce::String& left, juce::String& right)
{
    left = "PULL " + juce::String (typed.getParam (pPull), 2) + "   .   REDSHIFT " + juce::String (juce::roundToInt (typed.getParam (pRedshift))) + " %";
    right = "ECHO " + juce::String (typed.getParam (pAfter), 1) + " S";
}

void HorizonEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    const auto& v = stage.view;
    if (stage.live)
    {
        const int back = juce::roundToInt (typed.getParam (pBack));
        if (v.cut) s = ! v.falling ? "The track is gone for now" : back == bNextSound ? "Falling: back on the next sound" : v.nextBeats > 0.0f ? "Falling: back on beat " + juce::String (v.nextBeats, 0) : "Falling: back at the horizon";
        else s = typed.getParam (pMidi) > 0.5f ? "Click, play a note or automate Fall" : "Click, or automate Fall";
        return;
    }
    if (v.recording) { s = "Recording... (it stops when you stop playing)"; return; }
    if (v.armed) { s = "Armed: play your sound on the track"; return; }
    if (! sound.hasSound()) { s = "Press ARM INPUT and play something, or drop a sound on the plate"; return; }
    s = "Sound: " + sound.soundName() + "  (" + juce::String (sound.seconds(), 2) + " s)   .   " + (set.busy() ? "building the takes..." : "full, fall and last echo ready: drag them out");
}
