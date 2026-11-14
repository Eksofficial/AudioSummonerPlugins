#include "FarcallEditor.h"
#include <algorithm>
#include <cmath>

using namespace fcl;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void farcallPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff111a20);
        P.line = juce::Colour (0xff2c3e49);
        P.ink = juce::Colour (0xffe8eef0);
        P.dim = juce::Colour (0xff8a9ea8);
        P.accent = juce::Colour (0xff6fc0d8);
        P.accent2 = juce::Colour (0xffd9f1f7);
        P.glow = juce::Colour (0xff7ad0ea);
    }

    // the little bell beside the title
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        juce::Path b;
        b.startNewSubPath (r.getX(), r.getBottom() - 2.0f);
        b.quadraticTo (r.getX() + 1.0f, r.getY() + 4.0f, r.getCentreX(), r.getY() + 1.0f);
        b.quadraticTo (r.getRight() - 1.0f, r.getY() + 4.0f, r.getRight(), r.getBottom() - 2.0f);
        b.closeSubPath();
        g.setColour (c);
        g.fillPath (b);
        g.fillEllipse (r.getCentreX() - 2.0f, r.getBottom() - 3.5f, 4.0f, 4.0f);
    }

    const char* const kAbout =
        "Farcall puts any sound somewhere else: far away, in the next room, around a corner, or under water.\n\n"
        "Distance (drag the bell out on the field, or the ring) is a share of the Range in metres. With distance the sound gets quieter, the air eats "
        "the highs (Air), and the place takes over from the direct sound (Room; Space is what kind of place: an open field, a forest, a canyon with echoes, "
        "a hall, a cave).\n\n"
        "Barrier puts something in the way: a Wall (dull, quieter, a muffled room), a Corner (only the bent sound arrives: dull, off to one side, with "
        "reflections and more of the place), Water (very dark, a slow wobble, a low resonance), Glass (a window: the lows are lost, the thin highs ring) or a Pipe (hollow and tinny, with a metallic ring). Amount is how thick, how tight, how deep. The barrier fades "
        "in and out, so the dials can be automated.\n\n"
        "It works live on the track, and you can drop a file on the field to hear it through the place (PLAY SOUND in the settings plays it again). GO sends the sound along a path: Approach, Recede or Pass By (the Motion dial), from where the Distance dial is, at the Speed you set, with true Doppler and a pan that sweeps on a pass; Closest is how near it gets. Automate Go to start it at a set point. Haunted (a dial on the ring) adds a haunted place to the sound: a crypt, a cathedral, a cave, a flooded tunnel, catacombs or an abyss, with echoes, whispers, a presence and an optional bed of weather. "
        "In the background it renders the sound Near, Mid, Far, through a Wall, around a Corner and under Water, plus the dial as it is now. "
        "With Match levels (in the settings) every take comes out at the loudness of the original, so your game engine does the fading with its own curve. "
        "Drag the set out of the chip into your DAW or your game's project.";
}

juce::AudioProcessorEditor* FarcallTraits::createEditor (sk::SkProcessorBase& p)
{
    farcallPalette();
    return sk::rite::makeEditor<FarcallEditor> (static_cast<FarcallProcessor&> (p));
}

//==============================================================================
FarcallStage::FarcallStage (FarcallProcessor& p) : Stage (p), typed (p) {}

void FarcallStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

// the bell stands up and to the right of you; it moves out along that line
juce::Point<float> FarcallStage::sourcePos (float distPct) const
{
    const float u = std::pow (juce::jlimit (0.0f, 1.0f, distPct * 0.01f), 0.7f);
    return sk::rite::onCircle (centre(), 62.0f + 82.0f * u, 0.4f);   // clear of the Range label at the far end
}

void FarcallStage::update (float dt)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    wetSm += (view.wet - wetSm) * 0.2f;
    wallSm += (view.wall - wallSm) * 0.2f;
    cornerSm += (view.corner - cornerSm) * 0.2f;
    glassSm += (view.glass - glassSm) * 0.2f;
    pipeSm += (view.pipe - pipeSm) * 0.2f;
    waterSm += (view.water - waterSm) * 0.2f;
    cutSm += (juce::jlimit (0.0f, 1.0f, std::log (juce::jmax (200.0f, view.cutoff) / 200.0f) / std::log (100.0f)) - cutSm) * 0.2f;
    hitSm = juce::jmax (hitSm * 0.9f, view.in);
    waveT += dt;
    // a new ring leaves the bell now and then, more often when it is sounding
    if (waveT > 0.45f - 0.3f * view.in && view.in > 0.02f) { waveT = 0.0f; waves.push_back (0.0f); }
    for (auto& w : waves) w += dt * 0.55f;
    waves.erase (std::remove_if (waves.begin(), waves.end(), [] (float w) { return w > 1.0f; }), waves.end());
}

void FarcallStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto c = centre();
    const float t = (float) time;
    const float dpct = param (pDistance);
    const auto src = sourcePos (dpct);
    const auto toL = juce::Point<float> (c.x - src.x, c.y - src.y);
    const float len = juce::jmax (1.0f, std::hypot (toL.x, toL.y));
    const juce::Point<float> dir (toL.x / len, toL.y / len), nrm (-dir.y, dir.x);

    // distance rings, with the metres on them
    for (float f : { 0.25f, 0.5f, 1.0f })
    {
        const float r = 62.0f + 82.0f * std::pow (f, 0.7f);
        const float ly = f == 0.5f ? c.y - r + 1.0f : c.y + r - 11.0f;   // the middle ring's label goes on top, clear of the readout
        g.setColour (P.line.withAlpha (0.4f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.8f);
        g.setColour (P.dim.withAlpha (0.55f));
        g.setFont (mono (9.0f));
        g.drawText (juce::String (juce::roundToInt (f * param (pRange))) + " m", juce::Rectangle<float> (c.x - 30.0f, ly, 60.0f, 11.0f), juce::Justification::centred, false);
    }

    // the place: rings round you, stronger the more of the room you hear
    for (int i = 0; i < 3; ++i)
    {
        const float r = 34.0f + 30.0f * (float) i + 4.0f * std::sin (t * 0.8f + (float) i);
        arc (g, c, r, 0.0f, kTwoPi, P.accent.withAlpha (juce::jlimit (0.0f, 0.5f, wetSm * (0.5f - 0.12f * (float) i))), 3.0f);
    }

    // water: wavy lines across the whole field
    if (waterSm > 0.02f)
    {
        for (int k = 0; k < 9; ++k)
        {
            juce::Path p;
            const float y0 = c.y - 160.0f + 40.0f * (float) k;
            for (int x = -170; x <= 170; x += 10)
            {
                const float yy = y0 + 4.0f * std::sin ((float) x * 0.045f + t * 0.9f + (float) k);
                if (x == -170) p.startNewSubPath (c.x + (float) x, yy); else p.lineTo (c.x + (float) x, yy);
            }
            g.setColour (juce::Colour (0xff3a9ec0).withAlpha (0.28f * waterSm));
            g.strokePath (p, juce::PathStrokeType (1.2f));
        }
    }

    // the waves travelling from the bell to you: they blur and darken as the highs go
    const float soft = 1.0f - cutSm;
    for (float w : waves)
    {
        const juce::Point<float> pt (src.x + (c.x - src.x) * w, src.y + (c.y - src.y) * w);
        const float r = 6.0f + 26.0f * w;
        const float a = (1.0f - w) * (0.4f + 0.5f * levelSm) * (1.0f - 0.55f * wallSm);
        g.setColour (P.accent.withAlpha (juce::jlimit (0.0f, 1.0f, a * 0.25f * (1.0f + 3.0f * soft))));
        g.drawEllipse (pt.x - r, pt.y - r, r * 2.0f, r * 2.0f, 4.0f + 6.0f * soft);
        g.setColour (P.accent2.withAlpha (juce::jlimit (0.0f, 1.0f, a * (1.0f - soft))));
        g.drawEllipse (pt.x - r, pt.y - r, r * 2.0f, r * 2.0f, 1.0f);
    }

    // barriers stand on the line between you, never on top of you: at least 40 px out, and short of the bell
    const float away = juce::jlimit (40.0f, juce::jmax (40.0f, len - 14.0f), len * 0.55f);
    const juce::Point<float> bm (c.x + (src.x - c.x) * (away / len), c.y + (src.y - c.y) * (away / len));

    // the wall, across the line between you
    if (wallSm > 0.02f)
    {
        const juce::Point<float> m = bm;
        const float th = 5.0f + 10.0f * param (pAmount) * 0.01f;
        juce::Path wp;
        wp.addRectangle (-th * 0.5f, -46.0f, th, 92.0f);
        wp.applyTransform (juce::AffineTransform::rotation (std::atan2 (dir.y, dir.x), 0.0f, 0.0f).translated (m.x, m.y));
        g.setColour (juce::Colour (0xff2a2622).withAlpha (wallSm));
        g.fillPath (wp);
        g.setColour (P.dim.withAlpha (0.7f * wallSm));
        g.strokePath (wp, juce::PathStrokeType (1.0f));
    }
    // the corner: an L, and the way the sound bends round it
    if (cornerSm > 0.02f)
    {
        // the corner stands well out from you and short of the bell, with short arms
        const float cAway = juce::jlimit (34.0f, juce::jmax (34.0f, len - 34.0f), len * 0.5f);
        const juce::Point<float> m (c.x + (src.x - c.x) * (cAway / len), c.y + (src.y - c.y) * (cAway / len));
        const float armSrc = juce::jlimit (8.0f, 26.0f, len - cAway - 22.0f);
        const juce::Point<float> a1 (m.x - nrm.x * 38.0f, m.y - nrm.y * 38.0f), a2 (m.x + nrm.x * 4.0f, m.y + nrm.y * 4.0f);
        const juce::Point<float> a3 (a2.x - dir.x * armSrc, a2.y - dir.y * armSrc);
        juce::Path wp;
        wp.startNewSubPath (a1); wp.lineTo (a2); wp.lineTo (a3);
        g.setColour (juce::Colour (0xff2a2622).withAlpha (cornerSm));
        g.strokePath (wp, juce::PathStrokeType (9.0f, juce::PathStrokeType::mitered));
        g.setColour (P.dim.withAlpha (0.7f * cornerSm));
        g.strokePath (wp, juce::PathStrokeType (1.0f));
        // where the sound arrives from, at its strongest: the bent sound comes from the corner's edge, so the line
        // runs from you to that edge (brighter and thicker with the level), and only faintly on to the bell
        const float strong = juce::jlimit (0.0f, 1.0f, 0.45f + 0.8f * levelSm);
        const float dl = juce::jmax (1.0f, std::hypot (a2.x - c.x, a2.y - c.y));
        const juce::Point<float> from (c.x + (a2.x - c.x) * (16.0f / dl), c.y + (a2.y - c.y) * (16.0f / dl));
        g.setColour (P.dim.withAlpha (0.3f * cornerSm));
        g.drawLine (a2.x, a2.y, src.x, src.y, 1.0f);
        glow (g, a2, 14.0f, P.glow, 0.5f * strong * cornerSm);
        g.setColour (P.accent.withAlpha (strong * cornerSm));
        g.drawLine (from.x, from.y, a2.x, a2.y, 1.5f + 1.5f * levelSm);
        g.setColour (P.accent2.withAlpha (cornerSm));
        g.fillEllipse (a2.x - 3.5f, a2.y - 3.5f, 7.0f, 7.0f);
    }

    // glass: a thin pane with a slanting shine
    if (glassSm > 0.02f)
    {
        juce::Path gp;
        gp.addRoundedRectangle (-2.5f, -40.0f, 5.0f, 80.0f, 1.5f);
        gp.applyTransform (juce::AffineTransform::rotation (std::atan2 (dir.y, dir.x)).translated (bm.x, bm.y));
        g.setColour (juce::Colour (0xff8fd0e0).withAlpha (0.22f * glassSm));
        g.fillPath (gp);
        g.setColour (juce::Colour (0xffc8ecf4).withAlpha (0.8f * glassSm));
        g.strokePath (gp, juce::PathStrokeType (1.0f));
        const juce::Point<float> s1 (bm.x + nrm.x * -26.0f - dir.x * 7.0f, bm.y + nrm.y * -26.0f - dir.y * 7.0f), s2 (bm.x + nrm.x * -8.0f + dir.x * 7.0f, bm.y + nrm.y * -8.0f + dir.y * 7.0f);
        g.setColour (juce::Colour (0xffffffff).withAlpha (0.7f * glassSm));
        g.drawLine (s1.x, s1.y, s2.x, s2.y, 1.4f);
    }
    // a pipe: a tube round the way the sound travels
    if (pipeSm > 0.02f)
    {
        const float a0 = 24.0f, a1 = juce::jmax (a0 + 10.0f, len - 14.0f);
        for (int side = -1; side <= 1; side += 2)
        {
            const juce::Point<float> p0 (c.x - dir.x * a0 + nrm.x * 9.0f * (float) side, c.y - dir.y * a0 + nrm.y * 9.0f * (float) side);
            const juce::Point<float> p1 (c.x - dir.x * a1 + nrm.x * 9.0f * (float) side, c.y - dir.y * a1 + nrm.y * 9.0f * (float) side);
            g.setColour (juce::Colour (0xff6c7480).withAlpha (0.85f * pipeSm));
            g.drawLine (p0.x, p0.y, p1.x, p1.y, 2.2f);
        }
        for (float f = a0; f <= a1; f += 22.0f)
        {
            const juce::Point<float> q (c.x + dir.x * -f, c.y + dir.y * -f);
            g.setColour (juce::Colour (0xff9aa4b2).withAlpha (0.8f * pipeSm));
            g.drawLine (q.x - nrm.x * 10.0f, q.y - nrm.y * 10.0f, q.x + nrm.x * 10.0f, q.y + nrm.y * 10.0f, 1.6f);
        }
    }

    // the bell
    {
        const float s = 1.0f + 0.25f * hitSm;
        glow (g, src, 22.0f * s, P.glow, 0.15f + 0.55f * hitSm);
        juce::Path b;
        b.startNewSubPath (src.x - 7.0f * s, src.y + 6.0f * s);
        b.quadraticTo (src.x - 7.0f * s, src.y - 8.0f * s, src.x, src.y - 9.0f * s);
        b.quadraticTo (src.x + 7.0f * s, src.y - 8.0f * s, src.x + 7.0f * s, src.y + 6.0f * s);
        b.closeSubPath();
        g.setColour (P.accent2.withAlpha (0.92f));
        g.fillPath (b);
        g.setColour (P.bg);
        g.fillEllipse (src.x - 1.8f, src.y + 6.0f * s - 1.5f, 3.6f, 3.6f);
    }

    // you
    {
        glow (g, c, 26.0f, P.glow, 0.2f + 0.4f * levelSm);
        g.setColour (P.bg);
        g.fillEllipse (c.x - 9.0f, c.y - 9.0f, 18.0f, 18.0f);
        g.setColour (P.accent2.withAlpha (0.9f));
        g.drawEllipse (c.x - 7.0f, c.y - 7.0f, 14.0f, 14.0f, 1.4f);
        g.fillEllipse (c.x - 2.0f, c.y - 2.0f, 4.0f, 4.0f);
    }

    // readout
    const float metres = haveView ? view.metres : dpct * 0.01f * param (pRange);
    g.setColour (P.ink);
    g.setFont (cinzel (18.0f).withExtraKerningFactor (0.08f));
    g.drawText (juce::String (metres < 10.0f ? juce::String (metres, 1) : juce::String (juce::roundToInt (metres))) + " m",
                juce::Rectangle<float> (c.x - 60.0f, c.y + 100.0f, 120.0f, 22.0f), juce::Justification::centred, false);
    g.setColour (P.accent);
    g.setFont (cinzel (10.0f).withExtraKerningFactor (0.3f));
    const int bar = juce::jlimit (0, 5, juce::roundToInt (param (pBarrier)));
    g.drawText ((juce::String (kSpaces[juce::jlimit (0, 4, juce::roundToInt (param (pSpace)))]) + (bar > 0 ? "  -  " + juce::String (kBarriers[bar]) : juce::String())).toUpperCase(),
                juce::Rectangle<float> (c.x - 120.0f, c.y + 122.0f, 240.0f, 14.0f), juce::Justification::centred, false);
    if (dropping)
    {
        g.setColour (P.accent.withAlpha (0.18f));
        g.fillEllipse (c.x - 150.0f, c.y - 150.0f, 300.0f, 300.0f);
        g.setColour (P.accent2);
        g.setFont (cinzel (13.0f).withExtraKerningFactor (0.2f));
        g.drawText ("DROP TO RING THE BELL", juce::Rectangle<float> (c.x - 150.0f, c.y - 10.0f, 300.0f, 20.0f), juce::Justification::centred, false);
    }
}

void FarcallStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    const auto c = centre();
    if (std::hypot (p.x - c.x, p.y - c.y) < 155.0f)
    {
        dragging = true;
        dragBegin (pDistance);
        follow (p);
    }
}

// the bell follows the pointer's distance from you
void FarcallStage::follow (juce::Point<float> p)
{
    const auto c = centre();
    const float r = std::hypot (p.x - c.x, p.y - c.y);
    const float u = juce::jlimit (0.0f, 1.0f, (r - 62.0f) / 82.0f);
    dragSet (std::pow (u, 1.0f / 0.7f) * 100.0f);
}

void FarcallStage::stageDrag (juce::Point<float> p, const juce::MouseEvent&)
{
    if (dragging) follow (p);
}

void FarcallStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pDistance, param (pDistance) + w.deltaY * 20.0f);
}

//==============================================================================
namespace
{
    double rmsOf (const std::vector<float>& L, const std::vector<float>& R, size_t n)
    {
        n = std::min ({ n, L.size(), R.size() });
        double s = 0.0;
        for (size_t i = 0; i < n; ++i) s += (double) L[i] * L[i] + (double) R[i] * R[i];
        return std::sqrt (s / (double) std::max<size_t> (1, n * 2));
    }
}

FarcallEditor::FarcallEditor (FarcallProcessor& p)
    : Editor (p, { "Farcall", kAbout, drawMark }), typed (p), stage (p), sound (p, Dsp::kMaxSeconds),
      set (p, "Farcall", [] (const sk::rite::TakeSet<FarcallProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<FarcallProcessor>::Out& out)
      {
          // the sound as it is (only used to level-match the takes)
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const size_t inLen = (size_t) std::max (1.0, s.meta[2] / ratio);
          double inRms = 0.0;
          {
              const size_t n = std::min<size_t> ((size_t) s.meta[2], s.audio.size());
              double acc = 0.0;
              for (size_t i = 0; i < n; ++i) acc += (double) s.audio[i] * s.audio[i];
              inRms = std::sqrt (acc / (double) std::max<size_t> (1, n));
          }
          const bool match = s.params[(size_t) pMatch] > 0.5f;
          const float range = juce::jmax (5.0f, s.params[(size_t) pRange]);
          const float pct[kTakes] = { juce::jmin (100.0f, 200.0f / range), 25.0f, 100.0f, 25.0f, 25.0f, 12.0f };
          const int barr[kTakes] = { 0, 0, 0, 1, 2, 3 };
          for (int k = 0; k <= kTakes; ++k)
          {
              auto p2 = s.params;
              if (k < kTakes) { p2[(size_t) pDistance] = pct[k]; p2[(size_t) pBarrier] = (float) barr[k]; }
              std::vector<float> L, R;
              if (! sk::render::renderOneShot<Dsp> (p2, s.seed, s.rate, s.audio, s.meta, cmdPlay, 30.0, cancel, L, R)) return false;
              if (match && k < kTakes)
              {
                  const double r = rmsOf (L, R, inLen);
                  double gain = r > 1.0e-9 ? inRms / r : 1.0;
                  gain = juce::jlimit (0.25, 60.0, gain);
                  float pk = 1.0e-6f;
                  for (size_t i = 0; i < L.size(); ++i) pk = juce::jmax (pk, std::abs (L[i]), std::abs (R[i]));
                  gain = juce::jmin (gain, 0.97 / (double) pk);
                  for (auto& v : L) v = (float) (v * gain);
                  for (auto& v : R) v = (float) (v * gain);
              }
              out.labels.push_back (k < kTakes ? juce::String (kTakeNames[k]) : "Dial " + juce::String (juce::roundToInt (s.params[(size_t) pDistance])) + "pct");
              out.L.push_back (std::move (L)); out.R.push_back (std::move (R));
          }
          return true;
      })
{
    setStage (stage);

    // seven dials on the ring, about 51 degrees apart
    // (2.1: ten dials, 36 degrees apart: Motion, Speed and the haunted place came out of the settings and onto the ring)
    static const struct { int param; const char* label; } dials[10] = {
        { pDistance, "Distance" }, { pRange, "Range" }, { pAir, "Air" }, { pRoom, "Room" }, { pSpace, "Space" }, { pBarrier, "Barrier" }, { pAmount, "Amount" },
        { pMotion, "Motion" }, { pSpeed, "Speed" }, { pHaunt, "Haunted" } };
    for (int i = 0; i < 10; ++i) nodes7[(size_t) i] = node (dials[i].param, dials[i].label, 360.0f * (float) i / 10.0f);

    nodes7[7]->choiceFont = 7.5f; nodes7[7]->choiceBoxW = 46.0f;   // Motion: 'Approach' fits

    goButton = button ("GO", [this]
    {
        typed.sendCommand (cmdGo);   // sends the sound along its path (the Motion and Speed dials, Closest in the settings) and plays the bound sound
    });
    goButton->setTooltip ("Send the sound on its way: Approach, Recede or Pass By (the Motion dial), starting from where the Distance dial is, at the Speed you set, with the pitch bending as it moves. Plays your dropped sound too.");

    chip.readyText = "DRAG THE SET";
    chip.busyText = "RINGING THE SET...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag the sound Near, Mid, Far, through a Wall, around a Corner, under Water, and as the dial is now, into your DAW or game project. Right-click to save copies.");
    setDragSet (chip);

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (sound.load (f, err)) { msg = "Bound: " + f.getFileNameWithoutExtension(); typed.sendCommand (cmdPlay); }
        else msg = err;
        msgTicks = 30;
    };

    setting (pClosest, "Closest");
    setting (pDoppler, "Doppler");
    setting (pGround, "Ground");
    setting (pScatter, "Scatter");
    settingsPage();
    setting (pHEchoes, "Echoes");
    setting (pHWhispers, "Whispers");
    setting (pHPresence, "Presence");
    setting (pHWeather, "Weather");
    settingsPage();
    setting (pBody, "Barrier Body");
    setting (pMatch, "Match levels");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
    settingButton ("PLAY SOUND", [this] { typed.sendCommand (cmdPlay); })->setTooltip ("Play the bound sound through the field again.");
    settingButton ("LOAD FILE", [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) { msg = e; msgTicks = 30; } }); });
    settingButton ("FORGET SOUND", [this] { sound.forget(); });
}

void FarcallEditor::tick()
{
    if (stage.haveView)
    {
        const auto& v = stage.view;
        const bool changed = sound.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures) sound.captured();
        lastCaptures = v.captures;
        set.poll (changed, sound.hasSound());
        {
            static const char* const kMotionWord[] = { "GO", "GO: APPROACH", "GO: RECEDE", "GO: PASS BY" };
            const int mo = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pMotion)));
            goButton->setToggleState (v.moving, juce::dontSendNotification);
            goButton->setButtonText (v.moving ? "MOVING..." : kMotionWord[mo]);
        }
        nodes7[0]->lit = juce::jlimit (0.0f, 1.0f, v.in);
        nodes7[3]->lit = v.wet;
        nodes7[5]->lit = juce::jmax (juce::jmax (v.wall, v.corner, v.water), juce::jmax (v.glass, v.pipe));
        for (auto* n : { nodes7[0], nodes7[3], nodes7[5] }) n->repaint();
    }
    if (msgTicks > 0) --msgTicks;
}

void FarcallEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    if (! sound.hasSound()) { s = (stage.view.recording ? juce::String ("Recording...") : juce::String ("Drop a sound on the field")) + "   .   it still carries the track live"; return; }
    s = "Sound: " + sound.soundName() + "  (" + juce::String (sound.seconds(), 2) + " s)   .   " + (set.busy() ? "ringing the set..." : "set ready");
}
