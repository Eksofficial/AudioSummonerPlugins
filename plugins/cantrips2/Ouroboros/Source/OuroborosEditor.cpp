#include "OuroborosEditor.h"
#include <algorithm>
#include <cmath>

using namespace our;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void ouroborosPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff111a14);
        P.line = juce::Colour (0xff2b4033);
        P.ink = juce::Colour (0xffeaf0e4);
        P.dim = juce::Colour (0xff8ca190);
        P.accent = juce::Colour (0xff7fd08a);
        P.accent2 = juce::Colour (0xffe4f5d0);
        P.glow = juce::Colour (0xff8be89a);
        sk::rite::applyAccess();   // the person's Accessible look (SkAccess.h), if on: light, 7:1 text, heavier lines
    }

    // the little serpent ring beside the title
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        g.drawEllipse (r.reduced (2.0f), 2.2f);
        juce::Path head;
        head.addTriangle (r.getCentreX() - 3.5f, r.getY() - 1.0f, r.getCentreX() + 3.5f, r.getY() + 1.0f, r.getCentreX() - 1.0f, r.getY() + 5.0f);
        g.fillPath (head);
    }

    const char* const kAbout =
        "Ouroboros turns any sound into a seamless loop: the serpent that bites its own tail.\n\n"
        "ARM INPUT and play something (or drop a file on the ring), and your sound is drawn round the ring. Ouroboros takes a stretch of it (Start: where the loop begins; End: where it goes back to the start) and hunts for the best place to join its tail to its head: it compares the sound at every candidate length "
        "with the start of the loop, widely (Match) and then sample by sample. The join (Seam: how long it is) fades the head into the tail's continuation, "
        "matching their levels, with an equal-gain law when they agree and an equal-power law when they don't. Smear blurs the join in time with a few grains "
        "(never at its two ends), so a hit or a word at the seam melts instead of repeating.\n\n"
        "AUDITION plays the loop on the track (double-click the ring too); the middle shows its length and how well the join matches. Match widens the search, "
        "and the loop can come out a little different from the length you asked for. The loop is rendered in the background as you change things: drag it out "
        "of the chip into your DAW or your game's project.\n\n"
        "Breathe makes the loop sway like something alive: a slow swell of pitch and time with exactly one breath per pass, so it still joins perfectly. "
        "Ghost mixes in a second copy of the loop half a loop away, so the join is never alone. Both are 0 by default, and then the loop is exactly as before.";
}

juce::AudioProcessorEditor* OuroborosTraits::createEditor (sk::SkProcessorBase& p)
{
    ouroborosPalette();
    return sk::rite::makeEditor<OuroborosEditor> (static_cast<OuroborosProcessor&> (p));
}

//==============================================================================
OuroborosStage::OuroborosStage (OuroborosProcessor& p) : Stage (p), typed (p) {}

void OuroborosStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

void OuroborosStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    joinSm += (view.join - joinSm) * 0.15f;
    startSm += (view.startFrac - startSm) * 0.2f;
    endSm += (view.endFrac - endSm) * 0.2f;
    headSm = view.head;
    seamSm += ((view.loopSec > 0.0f ? juce::jlimit (0.0f, 0.5f, view.seamSec / juce::jmax (0.01f, view.seconds)) : 0.0f) - seamSm) * 0.2f;
}

void OuroborosStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto c = centre();
    const float t = (float) time;
    const float R = 112.0f;
    const bool has = ! wave.empty();
    const int nb = (int) wave.size();
    const bool acc = sk::access::on();   // the accessible look: solid strokes at least 2 px, no glows, letters at the loop's ends, words not only colour

    // the ring the serpent lies on
    g.setColour (acc ? P.line : P.line.withAlpha (0.6f));
    g.drawEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f, acc ? 2.0f : 0.8f);

    // the sound, round the ring: the part that becomes the loop is lit
    if (has)
    {
        auto bin = [&] (int i) { return wave[(size_t) juce::jlimit (0, nb - 1, i)]; };
        for (int pass = 0; pass < 2; ++pass)
        {
            juce::Path p;
            for (int i = 0; i <= nb; ++i)
            {
                const float u = (float) i / (float) nb;
                const bool inLoop = u >= startSm && u <= endSm && view.hasLoop;
                if ((pass == 1) != inLoop) continue;
                const float a = u * kTwoPi;
                const float amp = 2.0f + 30.0f * std::sqrt (bin (i));
                const auto o = onCircle (c, R + amp, a), in = onCircle (c, R - amp, a);
                p.startNewSubPath (in);
                p.lineTo (o);
            }
            g.setColour (acc ? (pass == 0 ? P.line : P.accent) : (pass == 0 ? P.dim.withAlpha (0.35f) : P.accent.withAlpha (0.85f)));
            g.strokePath (p, juce::PathStrokeType (acc ? (pass == 0 ? 2.0f : 3.2f) : (pass == 0 ? 1.4f : 1.8f)));
        }
    }
    else
    {
        // nothing yet: a quiet ripple, breathing
        juce::Path p;
        for (int i = 0; i <= 180; ++i)
        {
            const float a = kTwoPi * (float) i / 180.0f;
            const auto q = onCircle (c, R + 2.5f * std::sin (a * 7.0f + t * 1.4f), a);
            if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
        }
        g.setColour (acc ? P.line : P.line.withAlpha (0.8f));
        g.strokePath (p, juce::PathStrokeType (acc ? 2.0f : 1.2f));
    }

    // the join: where the end of the loop (its tail) reaches back to its start (its head)
    if (has && view.hasLoop)
    {
        const float aHead = startSm * kTwoPi, aTail = juce::jmax (startSm, endSm - seamSm) * kTwoPi;
        const float j = juce::jlimit (0.0f, 1.0f, joinSm);
        const auto h = onCircle (c, R, aHead), tl = onCircle (c, R, aTail);
        arc (g, c, R + 7.0f, aHead, aHead + seamSm * kTwoPi, acc ? P.accent2 : P.accent2.withAlpha (0.3f + 0.5f * j), acc ? 4.0f : 3.0f);
        arc (g, c, R + 7.0f, aTail, aTail + seamSm * kTwoPi, acc ? P.accent2 : P.accent2.withAlpha (0.3f + 0.5f * j), acc ? 4.0f : 3.0f);
        if (acc)   // the loop's two ends are named, so they do not rest on a colour: a tick through the ring and a lettered tab inside it (S start, E end)
        {
            g.setFont (cinzel (sk::access::text (12.0f)));
            for (int k = 0; k < 2; ++k)
            {
                const float a = k == 0 ? startSm * kTwoPi : endSm * kTwoPi;
                const auto q = onCircle (c, R - 68.0f, a);
                g.setColour (P.ink);
                g.drawLine (juce::Line<float> (onCircle (c, R - 58.0f, a), onCircle (c, R + 36.0f, a)), 2.0f);
                g.setColour (P.bg);
                g.fillEllipse (q.x - 10.0f, q.y - 10.0f, 20.0f, 20.0f);
                g.setColour (P.ink);
                g.drawEllipse (q.x - 10.0f, q.y - 10.0f, 20.0f, 20.0f, 2.0f);
                g.drawText (k == 0 ? "S" : "E", juce::Rectangle<float> (q.x - 10.0f, q.y - 10.0f, 20.0f, 20.0f), juce::Justification::centred, false);
            }
        }
        juce::Path bite;
        bite.startNewSubPath (tl);
        bite.quadraticTo (c.x + (h.x + tl.x - 2.0f * c.x) * 0.1f, c.y + (h.y + tl.y - 2.0f * c.y) * 0.1f, h.x, h.y);
        g.setColour (acc ? P.accent : P.accent.withAlpha (0.35f + 0.5f * j));
        g.strokePath (bite, juce::PathStrokeType (acc ? 2.0f + 1.5f * j : 1.0f + 1.5f * j));
        if (! acc) glow (g, h, 16.0f, P.glow, 0.15f + 0.5f * j);
        juce::Path tri;
        tri.addTriangle (h.x - 5.0f, h.y - 5.0f, h.x + 5.0f, h.y - 3.0f, h.x - 1.0f, h.y + 6.0f);
        g.setColour (P.accent2);
        g.fillPath (tri);
    }

    // building: a spark runs round while the search works
    if (haveView && view.build < 0.999f)
    {
        arc (g, c, R + 22.0f, 0.0f, kTwoPi * view.build, acc ? P.accent : P.accent.withAlpha (0.8f), acc ? 3.0f : 2.0f);
        const auto sp = onCircle (c, R + 22.0f, kTwoPi * view.build);
        if (! acc) glow (g, sp, 10.0f, P.glow, 0.8f);
    }

    // the auditioning spark, running round the loop
    if (haveView && view.playing && view.hasLoop && has)
    {
        const float u = startSm + (endSm - startSm) * headSm;
        const auto sp = onCircle (c, R, u * kTwoPi);
        if (! acc) glow (g, sp, 18.0f, P.glow, 0.8f);
        g.setColour (P.accent2);
        g.fillEllipse (sp.x - (acc ? 5.0f : 3.5f), sp.y - (acc ? 5.0f : 3.5f), acc ? 10.0f : 7.0f, acc ? 10.0f : 7.0f);
    }

    // the middle
    {
        if (! acc) glow (g, c, 60.0f, P.glow, 0.05f + 0.35f * levelSm);
        g.setColour (P.ink);
        g.setFont (cinzel (24.0f).withExtraKerningFactor (0.06f));
        g.drawText (view.hasLoop ? juce::String (view.loopSec, view.loopSec < 10.0f ? 2 : 1) + " s" : juce::String ("--"),
                    juce::Rectangle<float> (c.x - 70.0f, c.y - 24.0f, 140.0f, 28.0f), juce::Justification::centred, false);
        g.setColour (P.accent);
        g.setFont (cinzel (sk::access::text (10.5f)).withExtraKerningFactor (acc ? 0.1f : 0.3f));
        juce::String q = "NO SOUND";
        if (view.hasLoop)
        {
            const float j = view.join;
            q = "JOIN " + juce::String (juce::roundToInt (j * 100.0f)) + "%  " + (j > 0.9f ? "SEAMLESS" : (j > 0.6f ? "GOOD" : (j > 0.3f ? "SMEARED" : "HIDDEN BY BLUR")));
        }
        else if (view.hasSound) q = "BINDING THE LOOP";
        if (acc && view.hasLoop)   // two short lines instead of one long one: the number, then the word
        {
            g.drawText (q.upToFirstOccurrenceOf ("%", true, false), juce::Rectangle<float> (c.x - 100.0f, c.y + 6.0f, 200.0f, 17.0f), juce::Justification::centred, false);
            g.drawText (q.fromFirstOccurrenceOf ("%", false, false).trim(), juce::Rectangle<float> (c.x - 100.0f, c.y + 23.0f, 200.0f, 17.0f), juce::Justification::centred, false);
        }
        else
            g.drawText (q, juce::Rectangle<float> (c.x - 100.0f, c.y + 6.0f, 200.0f, acc ? 17.0f : 14.0f), juce::Justification::centred, false);
        const int breathe = juce::roundToInt (param (pBreathe)), ghost = juce::roundToInt (param (pGhost));
        if ((breathe != 0 || ghost != 0) && view.hasLoop)
        {
            g.setColour (acc ? P.ink : P.accent2.withAlpha (0.85f));
            g.setFont (cinzel (sk::access::text (9.5f)).withExtraKerningFactor (acc ? 0.1f : 0.25f));
            if (acc)
            {
                float y = c.y + 43.0f;
                if (breathe != 0) { g.drawText ("BREATHES " + juce::String (breathe) + "%", juce::Rectangle<float> (c.x - 90.0f, y, 180.0f, 16.0f), juce::Justification::centred, false); y += 15.0f; }
                if (ghost != 0)   g.drawText ("GHOST " + juce::String (ghost) + "%", juce::Rectangle<float> (c.x - 90.0f, y, 180.0f, 16.0f), juce::Justification::centred, false);
            }
            else
            g.drawText (juce::String (breathe != 0 ? "BREATHES " + juce::String (breathe) + "%" : juce::String()) + (breathe != 0 && ghost != 0 ? "  -  " : "") + (ghost != 0 ? "GHOST " + juce::String (ghost) + "%" : juce::String()),
                        juce::Rectangle<float> (c.x - 110.0f, c.y + 22.0f, 220.0f, 14.0f), juce::Justification::centred, false);
        }
    }

    if (dropping)
    {
        g.setColour (acc ? P.panel : P.accent.withAlpha (0.18f));
        g.fillEllipse (c.x - 150.0f, c.y - 150.0f, 300.0f, 300.0f);
        if (acc) { g.setColour (P.ink); g.drawEllipse (c.x - 150.0f, c.y - 150.0f, 300.0f, 300.0f, 3.0f); }
        g.setColour (acc ? P.ink : P.accent2);
        g.setFont (cinzel (13.0f).withExtraKerningFactor (0.2f));
        g.drawText ("DROP TO FEED THE SERPENT", juce::Rectangle<float> (c.x - 150.0f, c.y + 34.0f, 300.0f, 20.0f), juce::Justification::centred, false);
    }
}

//==============================================================================
OuroborosEditor::OuroborosEditor (OuroborosProcessor& p)
    : Editor (p, { "Ouroboros", kAbout, drawMark }), typed (p), stage (p), sound (p, Dsp::kMaxSeconds),
      set (p, "Ouroboros", [] (const sk::rite::TakeSet<OuroborosProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<OuroborosProcessor>::Out& out)
      {
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const int srcLen = juce::jmin ((int) s.meta[2], (int) s.audio.size());
          const int len = juce::jmax (1, (int) (srcLen / ratio));
          std::vector<float> rs ((size_t) len);
          sk::resampleSinc (s.audio.data(), srcLen, ratio, rs.data(), len);
          LoopBuilder b;
          b.prepare (len);
          LoopBuilder::Spec sp;
          sp.end = s.params[(size_t) pEnd] * 0.01;
          sp.start = s.params[(size_t) pStart] * 0.01; sp.seam = s.params[(size_t) pSeam] * 0.01;
          sp.match = s.params[(size_t) pMatch] * 0.01; sp.smear = s.params[(size_t) pSmear] * 0.01;
          sp.breathe = s.params[(size_t) pBreathe] * 0.01; sp.ghost = s.params[(size_t) pGhost] * 0.01;
          b.begin (rs.data(), len, s.rate, sp);
          while (! b.step (400000)) if (cancel.load()) return false;
          if (! b.good()) return false;
          std::vector<float> L (b.out.begin(), b.out.begin() + b.length());
          const float gain = (float) sk::dbToLin (s.params[(size_t) pOutput]);
          const float ceil = (float) sk::dbToLin (s.params[(size_t) pCeiling]);
          float pk = 1.0e-9f;
          for (auto& v : L) { v *= gain; pk = juce::jmax (pk, std::abs (v)); }
          if (pk > ceil) for (auto& v : L) v *= ceil / pk;
          out.labels.push_back (juce::String (b.length() / s.rate, 2) + "s loop");
          out.L.push_back (std::move (L));
          return true;
      })
{
    setStage (stage);

    // six dials on the ring, 60 degrees apart
    static const struct { int param; const char* label; } dials[6] = {
        { pEnd, "End" }, { pStart, "Start" }, { pSeam, "Seam" }, { pMatch, "Match" }, { pSmear, "Smear" }, { pBreathe, "Breathe" } };
    for (int i = 0; i < 6; ++i) nodes6[(size_t) i] = node (dials[i].param, dials[i].label, 60.0f * (float) i);

    armButton = button ("ARM INPUT", [this] { typed.sendCommand (cmdArm); });
    armButton->setTooltip ("Arm, then play something on the track: it is recorded as your sound and looped. Click again to cancel.");
    playButton = button ("AUDITION", [this] { typed.sendCommand (cmdPlay); });
    playButton->setTooltip ("Play the loop on the track (again to stop).");

    chip.readyText = "DRAG THE LOOP";
    chip.busyText = "BINDING LOOP...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag the seamless loop into your DAW or game project. Right-click to save a copy.");
    setDragSet (chip);

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (sound.load (f, err)) { msg = "Bound: " + f.getFileNameWithoutExtension(); typed.sendCommand (cmdPlay); }
        else msg = err;
        msgTicks = 30;
    };

    enableAccess (ouroborosPalette);   // the Accessible look switch, first in the settings
    setting (pGhost, "Ghost");
    setting (pPass, "Pass input");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
    settingButton ("LOAD FILE", [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) { msg = e; msgTicks = 30; } }); });
    settingButton ("FORGET SOUND", [this] { sound.forget(); });
}

void OuroborosEditor::tick()
{
    if (stage.haveView)
    {
        const auto& v = stage.view;
        const bool changed = sound.poll (v.memVersion);
        if (changed) stage.wave = sound.wave();
        if (lastCaptures >= 0 && v.captures != lastCaptures) { sound.captured(); stage.wave = sound.wave(); }
        lastCaptures = v.captures;
        set.poll (changed, sound.hasSound());
        armButton->setToggleState (v.armed || v.recording, juce::dontSendNotification);
        armButton->setButtonText (v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT"));
        playButton->setToggleState (v.playing, juce::dontSendNotification);
        playButton->busy = v.build < 0.999f;
        playButton->repaint();
        nodes6[2]->lit = v.join;
        nodes6[5]->lit = typed.getParam (pBreathe) > 0.5f || typed.getParam (pGhost) > 0.5f ? 0.7f : 0.0f;
        nodes6[2]->repaint();
        nodes6[5]->repaint();
    }
    if (msgTicks > 0) --msgTicks;
}

void OuroborosEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    if (! sound.hasSound()) { s = stage.view.recording ? juce::String ("Recording...") : (stage.view.armed ? juce::String ("Armed: play something on the track") : juce::String ("Drop a sound on the ring, or arm input")); return; }
    s = "Sound: " + sound.soundName() + "  (" + juce::String (sound.seconds(), 2) + " s)   .   " + (set.busy() ? "binding the loop..." : "loop ready");
}
