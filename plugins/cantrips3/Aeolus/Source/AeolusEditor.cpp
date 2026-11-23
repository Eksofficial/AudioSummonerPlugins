#include "AeolusEditor.h"
#include <algorithm>
#include <cmath>

using namespace aeo;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    const juce::Colour kGold (0xffb9a56b), kBright (0xfff1d589);

    void aeolusPalette()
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

    // the little mark beside the title: a harp
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        juce::Path f; f.startNewSubPath (r.getX() + 1.0f, r.getBottom()); f.lineTo (r.getX() + 1.0f, r.getY()); f.quadraticTo (r.getCentreX(), r.getY() - 2.0f, r.getRight(), r.getY() + 5.0f);
        g.strokePath (f, juce::PathStrokeType (1.4f));
        for (int i = 1; i <= 3; ++i) { const float x = r.getX() + r.getWidth() * (float) i / 4.0f; g.drawLine (x, r.getY() + 2.0f + (float) i, x, r.getBottom(), 1.0f); }
        g.drawLine (r.getX(), r.getBottom(), r.getRight(), r.getBottom(), 1.4f);
    }

    const char* const kAbout =
        "Aeolus is a ten-band frequency shaper that changes its curve with how loud the sound is. Like a wind harp, it sounds different in a breeze and in a gale.\n\n"
        "You draw two curves: a Calm curve (the gain at each frequency when the sound is quiet) and a Gale curve (when it is loud). Each string on the harp is a band (80 Hz to 12 kHz); drag its verdigris point for Calm and its gold point for Gale. "
        "Between Calm Level and Gale Level (the two dials on the left) the EQ morphs smoothly from one curve to the other, so a quiet passage and a loud one get different tone from the same plugin: a loudness contour, a mix that opens up when it swells, a harshness that is only tamed when it is loud.\n\n"
        "Follow: Whole sound lets one loudness decide the morph for every band; Each band lets every band follow its own level (a loud bass can leave the highs on their Calm curve). Gust is how fast the curve follows: short is a dynamic EQ, long is a slow tilt that follows the passage. Width is how wide each bell is, Tilt adds a slope to both curves. "
        "Process picks both channels, only the middle or only the sides. Match keeps the output as loud as the input; Mix is parallel. Shift-drag a point to move its string's Calm and Gale together; double-click a point to reset it; the wheel nudges the point under the pointer. SWAP exchanges the two curves.\n\n"
        "The response at each string's frequency is the gain you see, to a fraction of a dB (the two end strings are shelves). The filters are ordinary EQ bells in series, so there is no crossover and no phase smear, and with every point flat the sound passes untouched. "
        "For game assets: DISTANCE presets (5 m to 100 m, through a wall, around a corner, a far room, under a blanket) take the highs and the level down the way air and obstacles do; load one and adjust. SPEAKER (Phone, Handheld, Laptop, Earbuds, TV, Small radio) plays the sound as that speaker would, a narrower band with a presence bump and mono for the small ones: a monitor only, so switch it Off before you render. DELTA LISTEN plays only what the curve adds or takes away. A and B keep two complete settings to flip between. The footer shows loudness (LUFS) and crest factor in and out.\n\n"
        "On the card: the cream ribbon is the gain being applied now, and the wind blowing across the strings is the morph, stronger the closer the sound is to Gale.";
}

juce::AudioProcessorEditor* AeolusTraits::createEditor (sk::SkProcessorBase& p)
{
    aeolusPalette();
    return sk::rite::makeEditor<AeolusEditor> (static_cast<AeolusProcessor&> (p));
}

//==============================================================================
static constexpr float kCardW = 520.0f, kCardH = 420.0f;

AeolusStage::AeolusStage (AeolusProcessor& p) : Stage (p), typed (p), ab (p) {}

AeolusStage::Pt AeolusStage::pointAt (juce::Point<float> p) const
{
    Pt best; float bd = 12.0f;
    for (int b = 0; b < kBands; ++b)
        for (int gl = 0; gl < 2; ++gl)
        {
            const float x = stringX (b) + (gl ? 8.0f : -8.0f), y = yOf (param (gl ? galeParam (b) : calmParam (b)));
            const float d = std::hypot (p.x - x, p.y - y);
            if (d < bd) { bd = d; best.band = b; best.gale = gl != 0; }
        }
    return best;
}

void AeolusStage::stageMove (juce::Point<float> p)
{
    hover = pointAt (p);
    if (hover.band >= 0)
    {
        const float g = param (paramOf (hover));
        hoverText = juce::String (hover.gale ? "Gale " : "Calm ") + kBandNames[hover.band] + " Hz: " + (g >= 0 ? "+" : "") + juce::String (g, 1) + " dB";
    }
    else hoverText = {};
}

void AeolusStage::stageDown (juce::Point<float> p, const juce::MouseEvent& e)
{
    active = pointAt (p); dragging = false;
    if (active.band >= 0)
    {
        dragBegin (paramOf (active));
        dragY0 = p.y; dragBoth = e.mods.isShiftDown(); dragging = true;
        if (dragBoth)
        {
            Pt o = active; o.gale = ! o.gale;
            otherStart = param (paramOf (o));
            if (auto* pr = proc.state->getParameter (proc.info (paramOf (o)).id)) pr->beginChangeGesture();
        }
    }
}

void AeolusStage::stageDrag (juce::Point<float> p, const juce::MouseEvent&)
{
    if (! dragging) return;
    const float delta = (dragY0 - p.y) / 5.0f;
    dragSet (dragStartValue + delta);
    if (dragBoth)
    {
        Pt o = active; o.gale = ! o.gale;
        const auto& in = proc.info (paramOf (o));
        if (auto* pr = proc.state->getParameter (in.id)) pr->setValueNotifyingHost (pr->convertTo0to1 (juce::jlimit (in.lo, in.hi, otherStart + delta)));
    }
}

void AeolusStage::stageUp (juce::Point<float>, const juce::MouseEvent&)
{
    if (! dragging) return;
    dragEnd(); dragging = false;
    if (dragBoth) { Pt o = active; o.gale = ! o.gale; if (auto* pr = proc.state->getParameter (proc.info (paramOf (o)).id)) pr->endChangeGesture(); }
}

void AeolusStage::stageWheel (juce::Point<float> p, const juce::MouseWheelDetails& w)
{
    const Pt pt = pointAt (p);
    if (pt.band < 0) return;
    setParam (paramOf (pt), param (paramOf (pt)) + w.deltaY * 6.0f);
}

void AeolusStage::stageDouble (juce::Point<float> p)
{
    const Pt pt = pointAt (p);
    if (pt.band >= 0) resetParam (paramOf (pt));
}

void AeolusStage::update (float dt)
{
    if (typed.copyView (view)) haveView = true;
    if (! haveView) return;
    morphSm += (view.morph - morphSm) * 0.25f;
    for (int b = 0; b < kBands; ++b) { gainSm[(size_t) b] += (view.gain[(size_t) b] - gainSm[(size_t) b]) * 0.4f; bandSm[(size_t) b] += (view.bandMorph[(size_t) b] - bandSm[(size_t) b]) * 0.3f; }

    // the wind: streaks that cross the strings left to right, more and faster the nearer Gale
    const float lvl = juce::jlimit (0.0f, 1.0f, (view.levelDb + 70.0f) / 60.0f);
    if (rnd() < 0.15f + 0.8f * morphSm * lvl)
    {
        auto& w = wind[(size_t) nextWind]; nextWind = (nextWind + 1) % (int) wind.size();
        w.x = 58.0f; w.y = 74.0f + 220.0f * rnd(); w.vx = 90.0f + 260.0f * morphSm * (0.4f + rnd()); w.max = w.life = 0.8f + 1.4f * rnd();
    }
    for (auto& w : wind) if (w.life > 0.0f) { w.life -= dt; w.x += w.vx * dt; w.y += 6.0f * std::sin (w.x * 0.05f) * dt; }
}

void AeolusStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    if (! built)
    {
        built = true;
        card = sk::card::makeCard ((int) kCardW, (int) kCardH, pal().bg, kGold);
        harp = sk::card::stipple ((int) art::W, (int) art::H, art::makeDots());
    }
    const auto& P = pal();
    const float t = (float) time;

    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));
    g.drawImageTransformed (harp, juce::AffineTransform::scale (0.5f));

    // the wind
    for (const auto& w : wind)
    {
        if (w.life <= 0.0f) continue;
        const float u = w.life / w.max;
        g.setColour (P.accent2.withAlpha (0.35f * std::min (1.0f, u * 2.0f) * (0.4f + morphSm)));
        g.drawLine (w.x, w.y, w.x - 10.0f - 18.0f * morphSm, w.y, 0.9f);
    }

    // 0 dB
    g.setColour (P.line.withAlpha (0.8f)); g.drawLine (art::stringX0 - 16.0f, yOf (0.0f), stringX (kBands - 1) + 16.0f, yOf (0.0f), 0.8f);
    g.setColour (P.dim.withAlpha (0.7f)); g.setFont (mono (8.0f));
    for (float db : { -12.0f, 12.0f }) g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (60.0f, yOf (db) - 6.0f, 18.0f, 11.0f), juce::Justification::centredRight, false);

    // the width: each band's bell (the gain being applied, spread over its neighbours): Width 100 % reaches about to the next string
    {
        const float hw = art::stringDx * 0.9f * param (pWidth) / 100.0f, y0 = yOf (0.0f);
        for (int b = 0; b < kBands; ++b)
        {
            const float x0 = stringX (b), yn = yOf (haveView ? gainSm[(size_t) b] : param (calmParam (b)));
            if (std::abs (yn - y0) < 0.6f) continue;
            juce::Path bell; bell.startNewSubPath (x0 - hw * 1.7f, y0);
            for (float dx = -hw * 1.7f; dx <= hw * 1.7f; dx += 3.0f) { const float u = dx / hw; bell.lineTo (x0 + dx, y0 + (yn - y0) * std::exp (-u * u * 0.7f)); }
            bell.lineTo (x0 + hw * 1.7f, y0); bell.closeSubPath();
            g.setColour (P.accent.withAlpha (0.12f)); g.fillPath (bell);
            g.setColour (P.accent.withAlpha (0.28f)); g.strokePath (bell, juce::PathStrokeType (0.8f));
        }
    }

    // the strings
    for (int b = 0; b < kBands; ++b)
    {
        const float x = stringX (b), top = art::topY (x), amp = 0.3f + 2.2f * (haveView ? bandSm[(size_t) b] * 0.6f + morphSm * 0.4f : 0.0f);
        juce::Path s; s.startNewSubPath (x, top);
        for (float y = top; y <= art::botY; y += 5.0f) s.lineTo (x + amp * std::sin (y * 0.09f + t * (5.0f + (float) b * 0.6f)) * std::sin (3.14159f * (y - top) / (art::botY - top)), y);
        g.setColour (P.accent.withAlpha (0.32f + 0.35f * (haveView ? morphSm : 0.0f))); g.strokePath (s, juce::PathStrokeType (0.9f));
    }

    // the two curves, the points, and the gain being applied now
    juce::Path calmP, galeP, nowP; bool first = true;
    for (int b = 0; b < kBands; ++b)
    {
        const float xc = stringX (b) - 8.0f, xg = stringX (b) + 8.0f, x = stringX (b);
        const float yc = yOf (param (calmParam (b))), yg = yOf (param (galeParam (b))), yn = yOf (haveView ? gainSm[(size_t) b] : 0.0f);
        if (first) { calmP.startNewSubPath (xc, yc); galeP.startNewSubPath (xg, yg); nowP.startNewSubPath (x, yn); first = false; }
        else { calmP.lineTo (xc, yc); galeP.lineTo (xg, yg); nowP.lineTo (x, yn); }
    }
    g.setColour (P.accent.withAlpha (0.65f)); g.strokePath (calmP, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved));
    g.setColour (kBright.withAlpha (0.65f)); g.strokePath (galeP, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved));
    g.setColour (P.accent2.withAlpha (0.9f)); g.strokePath (nowP, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));
    for (int b = 0; b < kBands; ++b)
        for (int gl = 0; gl < 2; ++gl)
        {
            const float x = stringX (b) + (gl ? 8.0f : -8.0f), y = yOf (param (gl ? galeParam (b) : calmParam (b)));
            const bool on = (hover.band == b && hover.gale == (gl != 0)) || (dragging && active.band == b && active.gale == (gl != 0));
            if (on) glow (g, { x, y }, 12.0f, gl ? kBright : P.glow, 0.5f);
            g.setColour (gl ? kBright : P.accent); g.fillEllipse (x - 4.2f, y - 4.2f, 8.4f, 8.4f);
            g.setColour (P.bg); g.fillEllipse (x - 1.6f, y - 1.6f, 3.2f, 3.2f);
        }
    for (int b = 0; b < kBands; ++b)
    {
        const float x = stringX (b), yn = yOf (haveView ? gainSm[(size_t) b] : 0.0f);
        glow (g, { x, yn }, 7.0f, P.glow, 0.5f); g.setColour (P.accent2); g.fillEllipse (x - 2.2f, yn - 2.2f, 4.4f, 4.4f);
    }

    // the band names, on the sound box
    g.setFont (cinzel (8.5f).withExtraKerningFactor (0.1f));
    for (int b = 0; b < kBands; ++b)
    {
        const juce::Rectangle<float> r (stringX (b) - 17.0f, art::botY + 5.0f, 34.0f, 13.0f);
        g.setColour (P.bg.withAlpha (0.85f)); g.fillRoundedRectangle (r, 2.0f);
        g.setColour (P.ink); g.drawText (kBandNames[b], r, juce::Justification::centred, false);
    }

    // the loudness strip (1.2.0 showed only the wind): the level scale from -70 to 0 dB. Calm Level and Gale Level are its two ticks
    // (the verdigris zone below the first is all Calm, the gold zone above the second is all Gale, the gradient between is the morph),
    // the cream triangle is the loudness now, and the diamond is where the EQ has actually got to: Gust is how far it lags behind.
    {
        const float sx0 = 74.0f, sx1 = 446.0f, sy = 29.0f, sh = 7.0f;
        const auto xl = [&] (float db) { return sx0 + (sx1 - sx0) * juce::jlimit (0.0f, 1.0f, (db + 70.0f) / 70.0f); };
        const float calm = param (pCalmAt), gale = std::max (param (pGaleAt), calm + 3.0f);
        const float xc = xl (calm), xg = xl (gale);
        g.setColour (P.bg.withAlpha (0.88f)); g.fillRoundedRectangle (juce::Rectangle<float> (sx0 - 14.0f, sy - 16.0f, sx1 - sx0 + 28.0f, 48.0f), 4.0f);
        g.setColour (P.line.withAlpha (0.8f)); g.fillRect (sx0, sy, sx1 - sx0, sh);
        g.setColour (P.accent.withAlpha (0.85f)); g.fillRect (sx0, sy, xc - sx0, sh);
        g.setColour (kBright.withAlpha (0.85f)); g.fillRect (xg, sy, sx1 - xg, sh);
        g.setGradientFill (juce::ColourGradient (P.accent.withAlpha (0.85f), xc, 0.0f, kBright.withAlpha (0.85f), xg, 0.0f, false)); g.fillRect (xc, sy, xg - xc, sh);
        g.setColour (P.dim.withAlpha (0.8f)); g.setFont (mono (7.5f));
        for (float db : { -60.0f, -40.0f, -20.0f, 0.0f }) { g.drawLine (xl (db), sy + sh, xl (db), sy + sh + 3.0f, 0.8f); }
        // the two ticks and their numbers
        g.setColour (P.accent); g.fillRect (xc - 1.0f, sy - 5.0f, 2.0f, sh + 10.0f);
        g.setColour (kBright); g.fillRect (xg - 1.0f, sy - 5.0f, 2.0f, sh + 10.0f);
        g.setFont (cinzel (7.5f).withExtraKerningFactor (0.06f));
        g.setColour (P.accent); g.drawText ("CALM " + juce::String (juce::roundToInt (calm)), juce::Rectangle<float> (xc - 52.0f, sy + sh + 3.0f, 52.0f, 10.0f), juce::Justification::centredRight, false);
        g.setColour (kBright); g.drawText ("GALE " + juce::String (juce::roundToInt (gale)), juce::Rectangle<float> (xg, sy + sh + 3.0f, 52.0f, 10.0f), juce::Justification::centredLeft, false);
        if (haveView)
        {
            // the loudness now: a cream triangle over the bar
            const float xlv = xl (view.levelDb);
            juce::Path tri; tri.addTriangle (xlv - 4.0f, sy - 12.0f, xlv + 4.0f, sy - 12.0f, xlv, sy - 4.0f);
            g.setColour (P.accent2); g.fillPath (tri);
            // where the EQ has got to (the morph), on the bar between the ticks: the gap to the triangle is the Gust lag
            const float xm = xc + (xg - xc) * morphSm;
            glow (g, { xm, sy + sh * 0.5f }, 7.0f, P.glow, 0.5f);
            juce::Path dia; dia.addQuadrilateral (xm - 4.0f, sy + sh * 0.5f, xm, sy - 1.0f, xm + 4.0f, sy + sh * 0.5f, xm, sy + sh + 1.0f);
            g.setColour (P.accent2); g.fillPath (dia);
            if (std::abs (xm - xlv) > 3.0f) { g.setColour (P.accent2.withAlpha (0.45f)); g.drawLine (xlv, sy - 4.0f, xm, sy + 1.0f, 0.8f); }
        }
        g.setColour (P.dim); g.setFont (cinzel (7.0f).withExtraKerningFactor (0.08f));
        g.drawText ("GUST " + juce::String (juce::roundToInt (param (pGust))) + " MS", juce::Rectangle<float> (sx1 - 90.0f, sy - 14.0f, 90.0f, 9.0f), juce::Justification::centredRight, false);
        g.drawText ("LEVEL", juce::Rectangle<float> (sx0, sy - 14.0f, 60.0f, 9.0f), juce::Justification::centredLeft, false);
    }
}

//==============================================================================
AeolusEditor::AeolusEditor (AeolusProcessor& p)
    : Editor (p, { "Aeolus", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);

    // the five dials along the bottom of the card
    static const struct { int param; const char* label; float x; } dl[5] = {
        { pCalmAt, "Calm Level", 78.0f }, { pGaleAt, "Gale Level", 169.0f }, { pGust, "Gust", 260.0f }, { pTilt, "Tilt", 351.0f }, { pWidth, "Width", 442.0f } };
    for (auto& d : dl)
    {
        auto* n = node (d.param, d.label, 0.0f);
        n->setBounds ((int) (20.0f + d.x - 42.0f), (int) (70.0f + 332.0f), 84, 84);
    }

    // the bottom row (1.2.0): the switches used to sit on top of the harp
    auto* rb = button ("RESET", [this] { flatten(); }); rb->setTooltip ("Flatten both curves: every point back to 0 dB."); rb->wantW = 56;
    auto* sb = button ("SWAP", [this] { swapCurves(); }); sb->setTooltip ("Exchange the Calm and Gale curves."); sb->wantW = 56;
    deltaBtn = button ("Delta listen", [this] { setPlain (pDelta, typed.getParam (pDelta) > 0.5f ? 0.0f : 1.0f); });
    deltaBtn->setTooltip ("Hear only what the curves add or take away."); deltaBtn->wantW = 98;
    speakerBtn = button ("Speaker: Off", [this] { setPlain (pSpeaker, (float) ((juce::roundToInt (typed.getParam (pSpeaker)) + 1) % (int) kNumSpeakers)); });
    speakerBtn->setTooltip ("Preview the sound through a small speaker (monitor only). Click to step through the speakers."); speakerBtn->wantW = 104;
    matchBtn = button ("Match level", [this] { setPlain (pMatch, typed.getParam (pMatch) > 0.5f ? 0.0f : 1.0f); });
    matchBtn->setTooltip ("Keep the loudness the same with and without the curves."); matchBtn->wantW = 98;
    for (int i = 0; i < 2; ++i)
    {
        abBtn[i] = button (i == 0 ? "A" : "B", [this, i] { stage.abSlots().select (i); });
        abBtn[i]->setTooltip ("Two complete settings kept with the session. Click the other one to switch; a dot means it holds a setting."); abBtn[i]->wantW = 32;
    }

    setting (pFollow, "Follow");
    setting (pProcess, "Process");
    setting (pMix, "Mix");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
    resized();   // button() lays the row out before its width is set, so lay it out once more now
}

void AeolusEditor::setPlain (int param, float plain)
{
    if (auto* pr = typed.state->getParameter (typed.info (param).id)) { pr->beginChangeGesture(); pr->setValueNotifyingHost (pr->convertTo0to1 (plain)); pr->endChangeGesture(); }
}

void AeolusEditor::tick()
{
    auto& ab = stage.abSlots();
    deltaBtn->setToggleState (typed.getParam (pDelta) > 0.5f, juce::dontSendNotification);
    matchBtn->setToggleState (typed.getParam (pMatch) > 0.5f, juce::dontSendNotification);
    const int sp = juce::jlimit (0, (int) kNumSpeakers - 1, juce::roundToInt (typed.getParam (pSpeaker)));
    speakerBtn->setToggleState (sp > 0, juce::dontSendNotification);
    const juce::String st = sp == 0 ? juce::String ("Speaker: Off") : juce::String (kSpeakerNames[sp]);
    if (speakerBtn->getButtonText() != st) speakerBtn->setButtonText (st);
    for (int i = 0; i < 2; ++i)
    {
        abBtn[i]->setToggleState (ab.active() == i, juce::dontSendNotification);
        const juce::String t = juce::String (i == 0 ? "A" : "B") + (ab.filled (i) && ab.active() != i ? " ." : "");
        if (abBtn[i]->getButtonText() != t) abBtn[i]->setButtonText (t);
    }
}

void AeolusEditor::flatten()
{
    for (int i = 0; i < kBands * 2; ++i)
        if (auto* prm = typed.state->getParameter (typed.info (i).id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getDefaultValue()); prm->endChangeGesture(); }
}

void AeolusEditor::swapCurves()
{
    for (int b = 0; b < kBands; ++b)
    {
        auto* pc = typed.state->getParameter (typed.info (calmParam (b)).id);
        auto* pg = typed.state->getParameter (typed.info (galeParam (b)).id);
        if (pc == nullptr || pg == nullptr) continue;
        const float c = pc->getValue(), gv = pg->getValue();
        pc->beginChangeGesture(); pg->beginChangeGesture();
        pc->setValueNotifyingHost (gv); pg->setValueNotifyingHost (c);
        pc->endChangeGesture(); pg->endChangeGesture();
    }
}

void AeolusEditor::footer (juce::String& left, juce::String& right)
{
    if (! stage.haveView) { left = "IN"; right = "OUT"; return; }
    const auto& v = stage.view;
    left = "IN " + juce::String (v.inLufs, 1) + " LUFS   CREST " + juce::String (v.inCrest, 1) + " dB";
    right = "OUT " + juce::String (v.outLufs, 1) + " LUFS   CREST " + juce::String (v.outCrest, 1) + " dB";
}

void AeolusEditor::status (juce::String& s)
{
    if (typed.getParam (pDelta) > 0.5f) { s = "Delta: you hear only what the curve adds or takes away"; return; }
    if (typed.getParam (pSpeaker) > 0.5f) { s = juce::String ("Speaker preview: ") + kSpeakerNames[juce::jlimit (0, (int) kNumSpeakers - 1, juce::roundToInt (typed.getParam (pSpeaker)))] + " (monitor only, switch it Off to render)"; return; }
    if (stage.hoverText.isNotEmpty()) { s = stage.hoverText; return; }
    if (! stage.haveView) { s = "Drag the points: verdigris for when it is quiet, gold for when it is loud"; return; }
    s = "Wind " + juce::String (juce::roundToInt (stage.view.morph * 100.0f)) + " % toward Gale   .   level " + juce::String (stage.view.levelDb, 0) + " dB";
}
