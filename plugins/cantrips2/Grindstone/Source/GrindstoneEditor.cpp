#include "GrindstoneEditor.h"
#include <algorithm>
#include <cmath>

using namespace grn;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void grindstonePalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff1d1710);
        P.line = juce::Colour (0xff4a3b2a);
        P.ink = juce::Colour (0xfff4ead6);
        P.dim = juce::Colour (0xffa8967a);
        P.accent = juce::Colour (0xffe8a548);
        P.accent2 = juce::Colour (0xfffbe6b8);
        P.glow = juce::Colour (0xffffb04a);
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

    // the little flame beside the title
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        juce::Path p;
        p.startNewSubPath (r.getX() + r.getWidth() * 0.15f, r.getBottom());
        p.quadraticTo (r.getX() - 1.0f, r.getCentreY(), r.getCentreX(), r.getY());
        p.quadraticTo (r.getRight() + 1.0f, r.getCentreY(), r.getRight() - r.getWidth() * 0.15f, r.getBottom());
        p.closeSubPath();
        g.setColour (c);
        g.fillPath (p);
        g.setColour (sk::rite::pal().bg);
        g.fillEllipse (r.getCentreX() - 1.8f, r.getCentreY() + 1.0f, 3.6f, 5.0f);
    }

    const char* const kAbout =
        "Grindstone lets you walk through a sound with your hand. ARM INPUT and play something (or drop a file on the ring), and the sound is drawn round the ring "
        "with a flame on it: that is the playhead. Drag round the ring, or left and right across the middle (or automate Position) and the tiny slice under the flame keeps playing, so you can go "
        "through the sound slowly, quickly, backwards, or stand still on one instant of it. Move at exactly the sound's own speed and you hear it as it was recorded.\n\n"
        "Slice is how big that slice is (small is gritty, large is soft). Pitch shifts the slice, independent of how fast you move. Glide is how smoothly the flame follows "
        "you. Run is a motor: the playhead moves by itself from Position at Speed (100% is the sound at its own speed), and turning it off returns to Position.\n\n"
        "Moths turn the slice into a drone. As the Moths dial rises, moths gather round the flame: each plays its own long, soft slice of the sound near the playhead, "
        "wandering through the sound (Wander) on its own slow path, a little detuned, in its own place in the stereo field, breathing in and out. Stand still and "
        "the slice becomes an evolving drone. NEW MOTHS releases a different swarm; Lock Randomness keeps one.\n\n"
        "Stairs turn the slice into an endless rise, like the Shepard tone: a stack of copies of the slice an octave apart (Reach: how many octaves tall), all climbing "
        "together at Climb semitones per second (negative falls). The copies at the top fade out as new ones fade in at the bottom, so it seems to go up forever. "
        "Stand still on one instant, turn Stairs up, and that instant rises without end. The little lights inside the ring are the stack, climbing their spiral.";
}

juce::AudioProcessorEditor* GrindstoneTraits::createEditor (sk::SkProcessorBase& p)
{
    grindstonePalette();
    return sk::rite::makeEditor<GrindstoneEditor> (static_cast<GrindstoneProcessor&> (p));
}

//==============================================================================
GrindstoneStage::GrindstoneStage (GrindstoneProcessor& p) : Stage (p), typed (p) {}

void GrindstoneStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

float GrindstoneStage::angleOf (juce::Point<float> p)
{
    const auto c = centre();
    return std::atan2 (p.x - c.x, -(p.y - c.y));   // 0 = top, clockwise
}

void GrindstoneStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    // the flame follows the playhead round the ring (the short way)
    float d = view.pos - posSm;
    if (d > 0.5f) d -= 1.0f;
    if (d < -0.5f) d += 1.0f;
    posSm += d * 0.5f;
    if (posSm < 0.0f) posSm += 1.0f;
    if (posSm >= 1.0f) posSm -= 1.0f;
    for (int i = 0; i < kMoths; ++i)
    {
        float da = view.mothPos[(size_t) i] - mAng[(size_t) i];
        if (da > 0.5f) da -= 1.0f;
        if (da < -0.5f) da += 1.0f;
        mAng[(size_t) i] += da * 0.2f;
        mAmp[(size_t) i] += (view.mothAmp[(size_t) i] - mAmp[(size_t) i]) * 0.2f;
    }
}

void GrindstoneStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = cardOrPal();   // (light mode: the stage sits on a dark card)
    const auto c = centre();
    const float t = (float) time;
    const float R = 112.0f;
    const bool has = ! wave.empty();
    const int nb = (int) wave.size();

    g.setColour (P.line.withAlpha (0.6f));
    g.drawEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f, 0.8f);

    // the sound round the ring; what is near the playhead is lit
    if (has)
    {
        for (int pass = 0; pass < 2; ++pass)
        {
            juce::Path p;
            for (int i = 0; i < nb; ++i)
            {
                const float u = (float) i / (float) nb;
                float du = std::abs (u - posSm);
                du = juce::jmin (du, 1.0f - du);
                const bool near = du < 0.06f;
                if ((pass == 1) != near) continue;
                const float a = u * kTwoPi;
                const float amp = 2.0f + 30.0f * std::sqrt (wave[(size_t) i]);
                p.startNewSubPath (onCircle (c, R - amp, a));
                p.lineTo (onCircle (c, R + amp, a));
            }
            g.setColour (pass == 0 ? P.dim.withAlpha (0.38f) : P.accent.withAlpha (0.9f));
            g.strokePath (p, juce::PathStrokeType (pass == 0 ? 1.4f : 1.9f));
        }
    }
    else
    {
        juce::Path p;
        for (int i = 0; i <= 180; ++i)
        {
            const float a = kTwoPi * (float) i / 180.0f;
            const auto q = onCircle (c, R + 2.5f * std::sin (a * 5.0f + t * 1.2f), a);
            if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
        }
        g.setColour (P.line.withAlpha (0.8f));
        g.strokePath (p, juce::PathStrokeType (1.2f));
    }

    // the slice under the flame
    if (has && haveView && view.seconds > 0.05f)
    {
        const float wd = juce::jlimit (0.012f, 0.3f, param (pWindow) * 0.001f / view.seconds);
        arc (g, c, R + 5.0f, (posSm - wd * 0.5f) * kTwoPi, (posSm + wd * 0.5f) * kTwoPi, P.accent2.withAlpha (0.9f), 3.5f);
    }

    // the moths: each hangs where it is reading, close to the ring, fluttering
    if (has && haveView)
    {
        for (int i = 0; i < kMoths; ++i)
        {
            const float a = mAmp[(size_t) i];
            if (a < 0.02f) continue;
            const float ang = mAng[(size_t) i] * kTwoPi;
            const float rr = R + 20.0f + 9.0f * std::sin (t * 1.3f + (float) i * 1.9f) + 6.0f * (float) (i % 3);
            const auto q = onCircle (c, rr, ang);
            const float flap = 0.35f + 0.65f * std::abs (std::sin (t * (11.0f + (float) (i % 5)) + (float) i));
            const float s = 0.8f + 0.5f * a;
            glow (g, q, 12.0f * s, P.glow, 0.10f + 0.35f * a);
            g.setColour (P.accent2.withAlpha (juce::jlimit (0.0f, 1.0f, 0.25f + 0.75f * a)));
            g.fillEllipse (q.x - 5.0f * s, q.y - 2.2f * s * flap - 1.0f, 5.0f * s, 4.4f * s * flap);
            g.fillEllipse (q.x, q.y - 2.2f * s * flap - 1.0f, 5.0f * s, 4.4f * s * flap);
            g.setColour (P.ink.withAlpha (0.8f * a + 0.2f));
            g.fillEllipse (q.x - 1.0f, q.y - 2.0f, 2.0f, 4.0f);
        }
    }

    // the flame, on the playhead
    {
        const auto f = onCircle (c, R, posSm * kTwoPi);
        const float fl = 1.0f + 0.12f * std::sin (t * 17.0f) + 0.5f * levelSm;
        glow (g, f, 26.0f * fl, P.glow, 0.25f + 0.5f * levelSm);
        juce::Path fp;
        fp.startNewSubPath (f.x - 4.5f, f.y + 5.0f);
        fp.quadraticTo (f.x - 6.0f, f.y - 4.0f * fl, f.x, f.y - 11.0f * fl);
        fp.quadraticTo (f.x + 6.0f, f.y - 4.0f * fl, f.x + 4.5f, f.y + 5.0f);
        fp.closeSubPath();
        g.setColour (P.accent.withAlpha (0.95f));
        g.fillPath (fp);
        g.setColour (P.accent2);
        g.fillEllipse (f.x - 2.0f, f.y - 2.0f, 4.0f, 6.0f);
    }

    // the stairs: the stack of voices, climbing a spiral inside the ring
    if (haveView && view.stairV > 0)
    {
        juce::Path sp;
        for (int i = 0; i <= 60; ++i)
        {
            const float u = (float) i / 60.0f;
            const auto q = onCircle (c, 44.0f + 28.0f * u, u * kTwoPi);
            if (i == 0) sp.startNewSubPath (q); else sp.lineTo (q);
        }
        g.setColour (P.line.withAlpha (0.5f));
        g.strokePath (sp, juce::PathStrokeType (0.9f));
        for (int k = 0; k < view.stairV; ++k)
        {
            const float u = view.stairU[(size_t) k], a = juce::jlimit (0.0f, 1.0f, view.stairAmp[(size_t) k] * 1.6f);
            if (a < 0.02f) continue;
            const auto q = onCircle (c, 44.0f + 28.0f * u, u * kTwoPi);
            glow (g, q, 10.0f + 8.0f * a, P.glow, 0.15f + 0.5f * a);
            g.setColour (P.accent2.withAlpha (0.25f + 0.75f * a));
            g.fillEllipse (q.x - 1.5f - 2.0f * a, q.y - 1.5f - 2.0f * a, 3.0f + 4.0f * a, 3.0f + 4.0f * a);
        }
    }

    // the middle: where you are
    // the lines under the time are spaced wide; a long one gets just as much spacing as fits its width, so its end is never cut off
    const auto fitted = [] (float height, float spacing, const juce::String& t, float width)
    {
        const auto f = cinzel (height);
        while (spacing > 0.0f && juce::GlyphArrangement::getStringWidth (f.withExtraKerningFactor (spacing), t) > width) spacing -= 0.02f;
        return f.withExtraKerningFactor (juce::jmax (0.0f, spacing));
    };
    {
        const float secs = haveView ? view.pos * view.seconds : 0.0f;
        g.setColour (P.ink);
        g.setFont (cinzel (24.0f).withExtraKerningFactor (0.06f));
        g.drawText (has ? juce::String (secs, 2) + " s" : juce::String ("--"), juce::Rectangle<float> (c.x - 70.0f, c.y - 24.0f, 140.0f, 28.0f), juce::Justification::centred, false);
        g.setColour (P.accent);
        juce::String q = "NO SOUND";
        if (has)
        {
            if (haveView && view.running) q = "RUNNING  " + juce::String (juce::roundToInt (param (pSpeed))) + "%";
            else q = param (pMoths) > 0.5f ? "SCRUBBING, WITH MOTHS" : "SCRUBBING";
            if (haveView && view.stairV > 0) q = juce::String (view.climb >= 0.0f ? "CLIMBING " : "FALLING ") + juce::String (std::abs (view.climb), 1) + " ST/S";
            const float st = param (pPitch);
            if (std::abs (st) > 0.05f) q += "   " + juce::String (st > 0 ? "+" : "") + juce::String (st, 1) + " ST";
        }
        g.setFont (fitted (10.5f, 0.3f, q, 188.0f));
        g.drawText (q, juce::Rectangle<float> (c.x - 116.0f, c.y + 6.0f, 232.0f, 14.0f), juce::Justification::centred, false);
    }

    if (dropping)
    {
        g.setColour (P.accent.withAlpha (0.18f));
        g.fillEllipse (c.x - 150.0f, c.y - 150.0f, 300.0f, 300.0f);
        g.setColour (P.accent2);
        g.setFont (cinzel (13.0f).withExtraKerningFactor (0.2f));
        g.drawText ("DROP TO FEED THE WHEEL", juce::Rectangle<float> (c.x - 150.0f, c.y + 34.0f, 300.0f, 20.0f), juce::Justification::centred, false);
    }
}

void GrindstoneStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    const auto c = centre();
    if (std::hypot (p.x - c.x, p.y - c.y) < 155.0f)
    {
        dragging = true;
        lastAng = angleOf (p);
        accum = param (pPos);
        hubDrag = std::hypot (p.x - c.x, p.y - c.y) < 80.0f;   // the middle scrubs straight left and right; the ring turns the flame
        hubX = p.x;
        dragBegin (pPos);
    }
}

// the flame follows your hand round the ring; going round further than the ends stops at the ends
void GrindstoneStage::stageDrag (juce::Point<float> p, const juce::MouseEvent& e)
{
    if (! dragging) return;
    if (hubDrag)
    {
        // 300 px across the middle is the whole sound; Shift is ten times finer
        const float per = e.mods.isShiftDown() ? 3000.0f : 300.0f;
        accum = juce::jlimit (0.0f, 100.0f, accum + (p.x - hubX) / per * 100.0f);
        hubX = p.x;
        dragSet (accum);
        return;
    }
    const float a = angleOf (p);
    float d = a - lastAng;
    while (d > kPi) d -= kTwoPi;
    while (d < -kPi) d += kTwoPi;
    lastAng = a;
    accum = juce::jlimit (0.0f, 100.0f, accum + d / kTwoPi * 100.0f);
    dragSet (accum);
}

void GrindstoneStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pPos, param (pPos) + w.deltaY * 4.0f);
}

//==============================================================================
GrindstoneEditor::GrindstoneEditor (GrindstoneProcessor& p)
    : Editor (p, { "Grindstone", kAbout, drawMark, 0, 0, {}, {}, false, 0, "a sound, scrubbed by hand" }), typed (p), stage (p), sound (p, Dsp::kMaxSeconds)
{
    setStage (stage);

    // nine dials on the ring
    static const struct { int param; const char* label; } dials[9] = {
        { pPos, "Position" }, { pWindow, "Slice" }, { pPitch, "Pitch" }, { pMoths, "Moths" }, { pWander, "Wander" }, { pGlide, "Glide" }, { pSpeed, "Speed" },
        { pStairs, "Stairs" }, { pClimb, "Climb" } };
    for (int i = 0; i < 9; ++i) nodes9[(size_t) i] = node (dials[i].param, dials[i].label, 360.0f * (float) i / 9.0f);

    armButton = button ("ARM INPUT", [this] { typed.sendCommand (cmdArm); });
    armButton->setTooltip ("Arm, then play something on the track: it is recorded as your sound. Click again to cancel.");
    runButton = button ("RUN", [this] { setRun (typed.getParam (pRun) < 0.5f); });
    runButton->setTooltip ("The motor: the playhead moves by itself from Position at Speed. Off returns to Position.");
    button ("NEW MOTHS", [this] { typed.reroll(); })->setTooltip ("Release a different swarm: new paths, places and breaths. Lock Randomness keeps one.");

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (sound.load (f, err)) msg = "Bound: " + f.getFileNameWithoutExtension();
        else msg = err;
        msgTicks = 30;
    };

    sk::rite::dialsOnCard() = true;
    enableLightMode (grindstonePalette);   // the Light mode row, first in the settings
    setting (pReach, "Reach");
    setting (pPass, "Pass input");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
    settingButton ("LOAD FILE", [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) { msg = e; msgTicks = 30; } }); });
    settingButton ("FORGET SOUND", [this] { sound.forget(); });
}

void GrindstoneEditor::setRun (bool on)
{
    if (auto* prm = typed.state->getParameter (typed.info (pRun).id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (on ? 1.0f : 0.0f);
        prm->endChangeGesture();
    }
}

void GrindstoneEditor::tick()
{
    if (stage.haveView)
    {
        const auto& v = stage.view;
        if (sound.poll (v.memVersion)) stage.wave = sound.wave();
        if (lastCaptures >= 0 && v.captures != lastCaptures) { sound.captured(); stage.wave = sound.wave(); }
        lastCaptures = v.captures;
        armButton->setToggleState (v.armed || v.recording, juce::dontSendNotification);
        armButton->setButtonText (v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT"));
        runButton->setToggleState (typed.getParam (pRun) > 0.5f, juce::dontSendNotification);
        nodes9[0]->lit = v.level;
        nodes9[3]->lit = typed.getParam (pMoths) * 0.01f;
        nodes9[7]->lit = typed.getParam (pStairs) * 0.01f;
        for (auto* n : { nodes9[0], nodes9[3], nodes9[7] }) n->repaint();
    }
    if (msgTicks > 0) --msgTicks;
}

void GrindstoneEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    if (! sound.hasSound()) { s = stage.view.recording ? juce::String ("Recording...") : (stage.view.armed ? juce::String ("Armed: play something on the track") : juce::String ("Drop a sound on the wheel, or arm input")); return; }
    s = "Sound: " + sound.soundName() + "  (" + juce::String (sound.seconds(), 2) + " s)   .   slice " + juce::String (juce::roundToInt (typed.getParam (pWindow))) + " ms";
}
