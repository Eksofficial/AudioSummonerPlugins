#include "BlinkstepEditor.h"
#include <algorithm>
#include <cmath>

using namespace bks;
using sk::rite::cinzel;
using sk::rite::mono;

// Blinkstep 0.6: a Rite 2.0 window (SkRite2.h). Damage in the middle; the four failures, the clock and what starts a glitch round the
// disc; NEW SEED, KEEP, FREEZE and GLITCH; Ticks and the takes at the foot. Everything else is under the gear.

namespace
{
    const juce::Colour kAccent (0xff3fd1c4);
    const juce::Colour kFam[4] = { juce::Colour (0xffffc857), juce::Colour (0xffb48cff), juce::Colour (0xffff6b5e), juce::Colour (0xff8fe04a) };   // skip, drag, drop, corrupt

    void blinkstepPalette()
    {
        sk::rite2::slate (kAccent, juce::Colour (0xffd8f3ee), juce::Colour (0xff6ff0e2), juce::Colour (0xff080b0d));
    }

    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        // a disc with a piece knocked out of place
        g.setColour (c);
        const auto m = r.getCentre();
        juce::Path p; p.addCentredArc (m.x, m.y, 7.5f, 7.5f, 0.0f, 1.2f, 5.9f, true);
        g.strokePath (p, juce::PathStrokeType (1.5f));
        juce::Path q; q.addCentredArc (m.x + 1.8f, m.y - 2.2f, 7.5f, 7.5f, 0.0f, 0.0f, 0.95f, true);
        g.strokePath (q, juce::PathStrokeType (1.5f));
        g.fillEllipse (m.x - 1.5f, m.y - 1.5f, 3.0f, 3.0f);
    }

    // the four failures as small pictures (cells)
    void famIcon (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, int fam)
    {
        g.setColour (c);
        const float x = r.getX(), y = r.getY(), u = r.getWidth() / 24.0f;
        const juce::PathStrokeType st (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        juce::Path p;
        if (fam == fSkip)        // the same slice three times, a jump over them
        {
            for (int i = 0; i < 3; ++i) p.addRectangle (x + (3.0f + 6.5f * (float) i) * u, y + 13.0f * u, 4.5f * u, 7.0f * u);
            p.startNewSubPath (x + 18.0f * u, y + 9.0f * u); p.quadraticTo (x + 11.0f * u, y - 0.5f * u, x + 5.0f * u, y + 8.0f * u);
            p.lineTo (x + 5.0f * u, y + 4.0f * u); p.startNewSubPath (x + 5.0f * u, y + 8.0f * u); p.lineTo (x + 9.0f * u, y + 7.5f * u);
        }
        else if (fam == fDrag)   // a wave that slows down
        {
            p.startNewSubPath (x + 2.0f * u, y + 12.0f * u);
            for (int i = 1; i <= 48; ++i) { const float t = (float) i / 48.0f; p.lineTo (x + (2.0f + 20.0f * t) * u, y + (12.0f - (7.5f - 3.0f * t) * std::sin (juce::MathConstants<float>::twoPi * 3.4f * std::pow (t, 0.5f))) * u); }
        }
        else if (fam == fDrop)   // blocks, two missing
        {
            for (int i = 0; i < 9; ++i)
            {
                const auto b = juce::Rectangle<float> (x + (3.0f + 6.5f * (float) (i % 3)) * u, y + (3.0f + 6.5f * (float) (i / 3)) * u, 5.0f * u, 5.0f * u);
                if (i == 1 || i == 5 || i == 6) g.drawRect (b, 0.8f); else g.fillRect (b);
            }
        }
        else                     // a wave turned to steps
        {
            static const float s[7] = { 13, 6, 17, 9, 19, 5, 12 };
            p.startNewSubPath (x + 2.0f * u, y + s[0] * u);
            for (int i = 0; i < 7; ++i) { p.lineTo (x + (2.0f + 2.85f * (float) i) * u, y + s[i] * u); p.lineTo (x + (2.0f + 2.85f * (float) (i + 1)) * u, y + s[i] * u); }
        }
        g.strokePath (p, juce::PathStrokeType (st));
    }

    const char* const kAbout =
        "Blinkstep is a playback buffer that fails. Put it on a voice, a machine, a beat or an interface sound and turn DAMAGE: a little gives a rare glitch, half breaks every other beat, 100 is total collapse. Turning it up keeps the glitches you already hear and adds more.\n\n"
        "The disc is your sound, 16 sectors to a turn, in time with the song (Clock). The rim shows which sectors are about to break; the laser shows where the sound is really read from. Four failures are weighed against each other: SKIP (stuck loops, repeats that speed up, jumps back), DRAG (tape stops, slews, pitch jumps, reverse, scrubs), DROP (dead sectors, gaps, lost packets, hanging frames) and CORRUPT (bits and sample rate, the wrong decoder, a scrambled channel). THROW flings every jump to another place round the listener.\n\n"
        "NEW SEED deals another set of glitches; the same seed always breaks the same way. KEEP holds the turn you are hearing. FREEZE catches the last sectors and goes round on them. GLITCH breaks it now, for as long as you hold it; so does any MIDI note, and its name picks the failure (C skip, D# drag, F# drop, A corrupt). Start On can also wait for the hits in your sound, or for notes alone.\n\n"
        "TICKS goes from faded jumps to the hard tick of a scratched disc. For finished files, press ARM and play a sound (or drop one on the disc) and drag the takes out: 4 or 8 different ones, or a ladder from Damage 0 to 100; loops, mono and loudness are under the gear.";
}

juce::AudioProcessorEditor* BlinkstepTraits::createEditor (sk::SkProcessorBase& p)
{
    blinkstepPalette();
    return sk::rite2::makeEditor<BlinkstepEditor> (static_cast<BlinkstepProcessor&> (p));
}

//==============================================================================
BlinkstepStage::BlinkstepStage (BlinkstepProcessor& p) : typed (p)
{
    setTooltip ("Your sound on a disc of 16 sectors. The rim: the sectors that will break. The bright line: where the sound is read from. SEED: click for the seed before this one. Drop a sound here to make takes of it.");
}

void BlinkstepStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files) if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

void BlinkstepStage::mouseDown (const juce::MouseEvent& e)
{
    if (e.x < 90 && e.y < 30 && onSeedBack) onSeedBack();   // SEED: back to the one before
}

void BlinkstepStage::update()
{
    if (typed.copyView (view)) haveView = true;
    const bool on = view.headMode >= 0 || view.dropMode >= 0 || view.corMode >= 0;
    const int jumps = view.jumps - lastJumps; lastJumps = view.jumps;
    if (jumps > 0)
    {
        jolt = juce::jmin (1.0f, jolt + 0.45f); joltDir = -joltDir;
        // bits of the disc break off where the laser lands
        const int fam = view.headMode >= hStop ? 1 : view.headMode >= 0 ? 0 : view.dropMode >= 0 ? 2 : 3;
        const auto q = at (view.head, 78.0f);
        for (int i = 0; i < juce::jmin (10, 3 + jumps); ++i)
        {
            auto& s = shards[(size_t) nextShard]; nextShard = (nextShard + 1) % (int) shards.size();
            const float a = rnd.nextFloat() * 6.28f, v = 0.6f + 2.6f * rnd.nextFloat();
            s = { q.x + (rnd.nextFloat() - 0.5f) * 30.0f, q.y + (rnd.nextFloat() - 0.5f) * 30.0f, std::cos (a) * v, std::sin (a) * v, 2.0f + 9.0f * rnd.nextFloat(), 1.0f + 1.6f * rnd.nextFloat(), 1.0f, fam };
        }
    }
    jolt *= 0.72f;
    for (auto& s : shards) if (s.life > 0.0f) { s.x += s.vx; s.y += s.vy; s.vx *= 0.9f; s.vy *= 0.9f; s.life -= 0.07f; }
    head = (head + 1) % (int) trail.size();
    trail[(size_t) head] = { view.head, std::abs (view.head - view.phase) > 0.0005f || view.frozen ? 1.0f : 0.0f };
    for (int i = 0; i < kSteps; ++i) { const float t = view.plan[(size_t) i] != 0 ? 0.35f + 0.65f * (float) view.sev[(size_t) i] * 0.01f : 0.0f; glowS[(size_t) i] += (t - glowS[(size_t) i]) * 0.3f; }
    if (on && view.thrown > 0.01f) { spark = 1.0f; sparkAz = view.az; } else spark *= 0.85f;

    // the hub's word stays long enough to read
    juce::String now; int fam = -1;
    if (view.headMode >= 0) { now = kHeadNames[view.headMode]; fam = view.headMode >= hStop ? 1 : 0; }
    else if (view.dropMode >= 0) { now = kDropNames[view.dropMode]; fam = 2; }
    else if (view.corMode >= 0) { now = kCorNames[view.corMode]; fam = 3; }
    if (now.isNotEmpty()) { shownName = now; nameFam = fam; nameHold = 7; }
    else if (nameHold > 0) --nameHold;
}

void BlinkstepStage::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::screenOrPal();
    const auto all = getLocalBounds().toFloat();
    sk::rite2::drawWell (g, all);
    g.saveState();
    { juce::Path clip; clip.addRoundedRectangle (all, 9.0f); g.reduceClipRegion (clip); }
    const float dmg = typed.getParam (pDamage) * 0.01f;
    const juce::Colour ice (0xffbfe6e1);

    g.saveState();
    g.addTransform (juce::AffineTransform::translation (jolt * joltDir * (2.0f + 3.0f * dmg), 0.0f));

    // the disc: a dark plate with hairline grooves
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff17252a), kCx - 40.0f, kCy - 60.0f, juce::Colour (0xff0b1114), kCx + 50.0f, kCy + 80.0f, true));
    g.fillEllipse (kCx - kOut - 2.0f, kCy - kOut - 2.0f, 2.0f * kOut + 4.0f, 2.0f * kOut + 4.0f);
    g.setColour (ice.withAlpha (0.05f));
    for (float r = kIn; r < kOut; r += 6.0f) g.drawEllipse (kCx - r, kCy - r, 2.0f * r, 2.0f * r, 0.7f);

    // bad sectors: a faint wedge in the failure's colour, under the sound
    for (int i = 0; i < kSteps; ++i)
    {
        const float a = glowS[(size_t) i];
        const int fam = mainFam (view.plan[(size_t) i]);
        if (a < 0.02f || fam < 0) continue;
        const float t0 = juce::MathConstants<float>::twoPi * (float) i / (float) kSteps, t1 = juce::MathConstants<float>::twoPi * (float) (i + 1) / (float) kSteps;
        juce::Path w; w.addPieSegment (kCx - kOut, kCy - kOut, 2.0f * kOut, 2.0f * kOut, t0, t1, kIn / kOut);
        g.setColour (kFam[fam].withAlpha (0.10f * a)); g.fillPath (w);
    }

    // the sound: one bar per 1/256 turn; the part just behind the write mark is brightest
    for (int i = 0; i < Dsp::kBins; ++i)
    {
        const float t = ((float) i + 0.5f) / (float) Dsp::kBins;
        float age = view.phase - t; if (age < 0.0f) age += 1.0f;                          // 0 = just written, 1 = about to be written over
        const float lv = std::sqrt ((float) view.level[(size_t) i] / 255.0f), fade = 0.35f + 0.65f * (1.0f - age);
        const int bits = view.fam[(size_t) i], fam = mainFam (bits);
        const float r0 = kIn + 2.0f, r1 = r0 + 1.5f + lv * (kOut - kIn - 6.0f);
        g.setColour ((fam < 0 ? ice.withAlpha (0.55f) : kFam[fam]).withMultipliedAlpha (fade));
        if ((bits & 8) != 0 && fam >= 0)
        {
            // bad data is drawn in blocks
            for (float r = r0; r < r1; r += 7.0f) { const auto a = at (t, r), b = at (t, juce::jmin (r1, r + 4.5f)); g.drawLine ({ a, b }, 1.9f); }
        }
        else { const auto a = at (t, r0), b = at (t, r1); g.drawLine ({ a, b }, fam < 0 ? 1.1f : 1.7f); }
    }

    // the rim: this turn's sectors, broken or whole
    for (int i = 0; i < kSteps; ++i)
    {
        const float gap = 0.022f, t0 = juce::MathConstants<float>::twoPi * (float) i / (float) kSteps + gap, t1 = juce::MathConstants<float>::twoPi * (float) (i + 1) / (float) kSteps - gap;
        const int bits = view.plan[(size_t) i], fam = mainFam (bits);
        const float a = glowS[(size_t) i];
        juce::Path arc; arc.addCentredArc (kCx, kCy, kRim, kRim, 0.0f, t0, t1, true);
        g.setColour (juce::Colour (0xff33454a)); g.strokePath (arc, juce::PathStrokeType (1.6f));
        if (fam >= 0 && a > 0.02f)
        {
            const float k = view.open ? 1.0f : 0.45f;
            g.setColour (kFam[fam].withAlpha ((0.35f + 0.65f * a) * k)); g.strokePath (arc, juce::PathStrokeType (2.0f + 3.2f * a));
            // a second failure in the same sector: a thin line inside
            int more = bits & ~(1 << fam);
            float r = kRim - 5.0f;
            for (int f = 0; f < 4; ++f) if (more & (1 << f)) { juce::Path b; b.addCentredArc (kCx, kCy, r, r, 0.0f, t0, t1, true); g.setColour (kFam[f].withAlpha (0.75f * k)); g.strokePath (b, juce::PathStrokeType (1.5f)); r -= 3.0f; }
        }
    }

    // the write mark, and the laser with the path it took
    { const auto a = at (view.phase, kIn), b = at (view.phase, kRim + 4.0f); g.setColour (ice.withAlpha (0.5f)); g.drawLine ({ a, b }, 1.0f); }
    const auto fcol = nameHold > 0 && nameFam >= 0 ? kFam[nameFam] : juce::Colour (0xffeafffb);
    for (int k = (int) trail.size() - 1; k > 0; --k)
    {
        const auto& p1 = trail[(size_t) ((head - k + 2 * (int) trail.size()) % (int) trail.size())];
        const auto& p2 = trail[(size_t) ((head - k + 1 + 2 * (int) trail.size()) % (int) trail.size())];
        if (p1[1] < 0.5f && p2[1] < 0.5f) continue;
        const float a = 1.0f - (float) k / (float) trail.size();
        g.setColour (fcol.withAlpha (0.55f * a * a)); g.drawLine ({ at (p1[0], 76.0f), at (p2[0], 76.0f) }, 1.0f + 1.6f * a);
    }
    {
        const auto a = at (view.head, kIn - 2.0f), b = at (view.head, kOut + 1.0f), c = at (view.head, 76.0f);
        sk::rite::glow (g, c, 26.0f, fcol, 0.35f);
        g.setColour (fcol.withAlpha (0.35f)); g.drawLine ({ a, b }, 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.95f)); g.drawLine ({ a, b }, 1.6f);
        g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
    }
    for (auto& s : shards) if (s.life > 0.0f) { g.setColour (kFam[s.fam].withAlpha (juce::jlimit (0.0f, 1.0f, s.life))); g.fillRect (s.x, s.y, s.w, s.h); }
    drawHub (g);
    g.restoreState();

    // where the sound was thrown: a spark on the ring round the disc (ahead at the top, you in the middle)
    if (spark > 0.03f)
    {
        const float turn = sparkAz / juce::MathConstants<float>::twoPi;
        const auto p = at (turn, kThrow);
        juce::Path arc; const float a = sparkAz; arc.addCentredArc (kCx, kCy, kThrow, kThrow, 0.0f, a - 0.22f, a + 0.22f, true);
        g.setColour (kAccent.withAlpha (0.8f * spark)); g.strokePath (arc, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        sk::rite::glow (g, p, 14.0f, kAccent, 0.7f * spark);
    }

    // the corners
    g.setFont (mono (9.0f, 0.04f));
    auto corner = [&] (const juce::String& s, juce::Justification j, juce::Colour c) { g.setColour (c); g.drawText (s, all.reduced (10.0f, 8.0f), j, false); };
    corner ((canGoBack ? "< SEED " : "SEED ") + juce::String::toHexString ((int) (typed.currentSeed() & 0xffffu)).toUpperCase().paddedLeft ('0', 4), juce::Justification::topLeft, canGoBack ? P.ink.withAlpha (0.85f) : P.dim);
    corner (view.kept ? "KEPT" : "TURN " + juce::String (view.turn + 1), juce::Justification::topRight, view.kept ? kAccent : P.dim);
    int bad = 0; for (auto b : view.plan) bad += b != 0;
    corner (juce::String (bad) + " / 16 BAD", juce::Justification::bottomLeft, bad > 0 ? P.ink.withAlpha (0.85f) : P.dim);
    corner (juce::roundToInt (typed.getParam (pStart)) == sHits && ! view.open ? "WAITING FOR A HIT" : juce::roundToInt (typed.getParam (pStart)) == sMidi && ! view.forced ? "WAITING FOR A NOTE" : juce::String (view.bpm, 0) + " BPM", juce::Justification::bottomRight, P.dim);

    if (dropping)
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillRect (all);
        g.setColour (P.ink); g.setFont (cinzel (13.0f).withExtraKerningFactor (0.2f));
        g.drawText ("DROP A SOUND FOR THE TAKES", all, juce::Justification::centred, false);
    }
    g.restoreState();
}

void BlinkstepStage::drawHub (juce::Graphics& g)
{
    const auto& P = sk::rite::screenOrPal();
    g.setColour (juce::Colour (0xff070a0c)); g.fillEllipse (kCx - kHub, kCy - kHub, 2.0f * kHub, 2.0f * kHub);
    const bool on = nameHold > 0 && nameFam >= 0;
    const auto c = on ? kFam[nameFam] : (view.frozen ? juce::Colour (0xff9fd8ff) : juce::Colour (0xff33454a));
    g.setColour (c.withAlpha (on ? 0.9f : 0.8f)); g.drawEllipse (kCx - kHub, kCy - kHub, 2.0f * kHub, 2.0f * kHub, on ? 1.8f : 1.1f);
    const auto r = juce::Rectangle<float> (kCx - kHub + 5.0f, kCy - 13.0f, 2.0f * kHub - 10.0f, 16.0f);
    g.setFont (cinzel (12.0f).withExtraKerningFactor (0.08f));
    g.setColour (on ? c.brighter (0.2f) : (view.frozen ? c : P.dim));
    const bool waiting = juce::roundToInt (typed.getParam (pDamage) * 10.0f) == 0;
    g.drawFittedText ((on ? shownName : juce::String (view.frozen ? "Frozen" : waiting ? "Clean" : "Reading")).toUpperCase(), r.toNearestInt(), juce::Justification::centred, 1, 0.65f);
    // which part of the sector: one mark each
    const int n = juce::jlimit (1, 16, view.div), cur = view.piece % n;
    if (on && n > 1)
    {
        const float w = juce::jmin (5.0f, 58.0f / (float) n), x0 = kCx - w * (float) n * 0.5f;
        for (int i = 0; i < n; ++i) { g.setColour (c.withAlpha (i == cur ? 1.0f : 0.28f)); g.fillRect (x0 + w * (float) i + 0.5f, kCy + 8.0f, juce::jmax (1.0f, w - 1.2f), i == cur ? 9.0f : 6.0f); }
    }
    else if (! on) { g.setFont (mono (8.5f)); g.setColour (P.dim.withAlpha (0.8f)); g.drawText (juce::String (juce::roundToInt (view.activity * 100.0f)) + " % BROKEN", r.translated (0.0f, 17.0f), juce::Justification::centred, false); }
}

//==============================================================================
BlinkstepEditor::BlinkstepEditor (BlinkstepProcessor& p)
    : Editor (p, { "Blinkstep", kAbout, drawMark, "breaks a sound in time with your project" }), typed (p), stage (p), sound (p, Dsp::kMaxSeconds),
      set (p, "Blinkstep", [this] (const sk::rite::TakeSet<BlinkstepProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<BlinkstepProcessor>::Out& out)
      {
          if (s.meta.size() < 5 || (int) s.params.size() < kNumParams) return false;
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const int len = juce::jmin ((int) s.meta[2], (int) s.audio.size());
          std::vector<float> src ((size_t) (len / ratio));
          if (src.size() < 256) return false;
          sk::resampleSinc (s.audio.data(), len, ratio, src.data(), (int) src.size());
          std::vector<float> prm (s.params.begin(), s.params.begin() + kNumParams);
          std::vector<render::Take> takes;
          if (! render::renderTakes (prm, src, s.rate, s.seed, takeBpm.load(), takes, &cancel)) return false;
          for (auto& t : takes) { out.labels.push_back (t.label); out.L.push_back (std::move (t.L)); out.R.push_back (std::move (t.R)); }
          return true;
      })
{
    setStage (stage);
    stage.onFile = [this] (const juce::File& f) { juce::String e; if (sound.load (f, e)) say ("Takes of " + f.getFileNameWithoutExtension()); else say (e); };

    // the cells: the four failures, then when
    using sk::rite2::Icon;
    const std::pair<bool, int> spots[4] = { { false, 0 }, { false, 1 }, { false, 2 }, { true, 0 } };
    for (int f = 0; f < 4; ++f)
    {
        auto& c = cell (spots[f].first, spots[f].second, pSkip + f, kFamilyNames[f]);
        c.iconFn = [f] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col) { famIcon (g, r, col, f); };
        c.tint = kFam[f];
        c.greyFn = [this, f] { return typed.getParam (pSkip + f) < 0.05f; };
        c.valueFn = [this, f] { const float v = typed.getParam (pSkip + f); return v < 0.05f ? juce::String ("never") : juce::String (juce::roundToInt (v)) + " %"; };
    }
    static const int freeMs[6] = { 60, 90, 130, 200, 320, 500 };
    auto& clock = cell (true, 1, pClock, "Clock", Icon::clock);
    clock.valueFn = [this] { const int c = juce::jlimit (0, 6, juce::roundToInt (typed.getParam (pClock))); return c < 6 ? juce::String (kClockNames[c]) : juce::String (juce::roundToInt (typed.getParam (pClockMs))) + " ms"; };
    clock.menuFn = [this] (juce::PopupMenu& m)
    {
        const int c = juce::roundToInt (typed.getParam (pClock)), ms = juce::roundToInt (typed.getParam (pClockMs));
        m.addSectionHeader ("One sector is");
        for (int i = 0; i < 6; ++i) m.addItem (i + 1, juce::String (kClockNames[i]) + " note", true, c == i);
        m.addSeparator();
        for (int i = 0; i < 6; ++i) m.addItem (10 + i, juce::String (freeMs[i]) + " ms, not in time", true, c == 6 && ms == freeMs[i]);
    };
    clock.pickFn = [this] (int r)
    {
        if (r < 10) { typed.setParamFromUi (pClock, (float) (r - 1)); return; }
        typed.setParamFromUi (pClockMs, (float) freeMs[juce::jlimit (0, 5, r - 10)]); typed.setParamFromUi (pClock, 6.0f);
    };
    cell (true, 2, pStart, "Start On", Icon::click);

    // the dials: one that matters
    knob (0, pThrow, "Throw");
    knob (1, pDamage, "Damage");
    knob (2, pMix, "Mix");

    seedPill = &actionPill ("New seed", [] { return false; }, [this] { newSeed(); }, "Deals another set of glitches. The same seed always breaks the same way. Click SEED on the screen to go back to the one before.");
    keepPill = &actionPill ("Keep", [this] { return typed.getParam (pKeep) > 0.5f; }, [this]
    {
        if (typed.getParam (pKeep) > 0.5f) { typed.setParamFromUi (pKeep, 0.0f); return; }
        typed.setParamFromUi (pKept, (float) (stage.view.turn + 1)); typed.setParamFromUi (pKeep, 1.0f);   // this very turn, saved with the session
        say ("This turn's glitches, again and again");
    }, p.paramHelp (pKeep));
    freezePill = &pill (pFreeze, "Freeze");
    glitchPill = &actionPill ("Glitch", [this] { return typed.getParam (pGlitch) > 0.5f; }, [] {}, p.paramHelp (pGlitch));
    glitchPill->tint = kFam[0];
    glitchPill->onStateChange = [this]
    {
        const bool down = glitchPill->isDown();
        if (down != glitchDown) { glitchDown = down; typed.setParamFromUi (pGlitch, down ? 1.0f : 0.0f); }
    };

    // the foot: how a jump sounds, and the takes
    footRow (0, pTicks, "Ticks");
    addAndMakeVisible (armButton);
    armButton.setTooltip ("Records the next sound on the track (up to 10 seconds): the takes are made of it. Or drop a file on the disc.");
    armButton.onClick = [this] { typed.sendCommand (cmdArm); };
    addAndMakeVisible (chip);
    chip.readyText = "DRAG THE TAKES";
    chip.busyText = "BREAKING...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return sound.hasSound() && set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Finished files of your sound, broken as it is set now: 4 takes, 8 takes, or a ladder from Damage 0 to 100 (choose under the gear). Right-click to save a copy.");

    for (auto [param, label] : { std::pair<int, const char*> { pCuts, "Cuts" }, { pTones, "Pitch jumps" }, { pVary, "Vary" }, { pSense, "Hit sense" }, { pClockMs, "Clock (Free)" },
                                 { pFreezeLen, "Freeze length" }, { pTakeSet, "Takes" }, { pLoop, "Loop takes" }, { pLoud, "Take loudness" }, { pMono, "Mono takes" },
                                 { pOutput, "Output" }, { pCeiling, "Ceiling" } })
        setting (param, label);
    settingButton ("LOAD SOUND", [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) say (e); }); });
    settingButton ("FORGET SOUND", [this] { sound.forget(); });
    enableLightMode (blinkstepPalette);
    stage.onSeedBack = [this] { lastSeed(); };
    resized();
}

BlinkstepEditor::~BlinkstepEditor()
{
    if (glitchDown) typed.setParamFromUi (pGlitch, 0.0f);   // (the window closed with the mouse still down)
}

void BlinkstepEditor::resized()
{
    Editor::resized();
    // four pills across the whole row, Arm beside the takes
    if (glitchPill != nullptr)
    {
        int x = 18;
        for (auto* b : { seedPill, keepPill, freezePill, glitchPill }) { b->setBounds (x, 482, 125, 30); x += 133; }
    }
    armButton.setBounds (28, 553, 110, 32);
    chip.setBounds (144, 554, kW - 30 - 144, 30);
}

void BlinkstepEditor::newSeed()
{
    seeds.push_back (typed.currentSeed()); if (seeds.size() > 64) seeds.erase (seeds.begin());
    stage.canGoBack = true;
    typed.reroll();
}

void BlinkstepEditor::lastSeed()
{
    if (seeds.empty()) { say ("There is no earlier seed since this window opened"); return; }
    typed.setSeed (seeds.back()); seeds.pop_back();
    stage.canGoBack = ! seeds.empty();
    say ("The seed before");
}

void BlinkstepEditor::tick()
{
    stage.update();
    if (stage.haveView)
    {
        const auto& v = stage.view;
        const double was = takeBpm.load(), now = v.bpm > 20.0f ? (double) v.bpm : 120.0;
        takeBpm.store (now);
        if (std::abs (now - was) > 0.05) set.renderNow();
        const bool changed = sound.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures) sound.captured();
        lastCaptures = v.captures;
        set.poll (changed, sound.hasSound());
        const juce::String arm = v.recording ? "Rec" : v.armed ? "Armed" : "Arm";
        if (armButton.getButtonText() != arm) armButton.setButtonText (arm);
        armButton.setToggleState (v.armed || v.recording, juce::dontSendNotification);
    }
    chip.repaint();
    if (msgTicks > 0) --msgTicks;
}

void BlinkstepEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    right = juce::String (kTakeSetNames[juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pTakeSet)))]) + (typed.getParam (pLoop) > 0.5f ? ", looped" : "");
}

void BlinkstepEditor::status (juce::String& s)
{
    const auto& v = stage.view;
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    if (v.recording) { s = "Recording... (it stops when you go quiet)"; return; }
    if (v.armed) { s = "Armed: play the sound on the track"; return; }
    if (! sound.hasSound()) { s = "Turn Damage. For takes: Arm and play a sound, or drop one on the disc"; return; }
    s = "Takes of " + sound.soundName() + "  (" + juce::String (sound.seconds(), 2) + " s)   .   " + (set.busy() ? "breaking them..." : "ready to drag");
}
