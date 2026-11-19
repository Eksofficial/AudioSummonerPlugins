#include "ShroomEditor.h"
#include <algorithm>
#include <cmath>

using namespace shr;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    // an old black card: cream text, verdigris for what is raised, rust for what is cut, worn gold for the border (the same card as Bell of Silence)
    const juce::Colour kGold (0xffb9a56b), kRust (0xffb0664a);

    void shroomPalette()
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

    // the little mark beside the title: a mushroom
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        juce::Path cap;
        cap.startNewSubPath (r.getX(), r.getCentreY() + 1.0f);
        cap.cubicTo (r.getX(), r.getY() - 1.0f, r.getRight(), r.getY() - 1.0f, r.getRight(), r.getCentreY() + 1.0f);
        cap.closeSubPath();
        g.strokePath (cap, juce::PathStrokeType (1.4f));
        g.drawRect (r.getCentreX() - 2.5f, r.getCentreY() + 1.0f, 5.0f, r.getHeight() * 0.5f, 1.2f);
        g.fillEllipse (r.getCentreX() - 4.5f, r.getY() + 3.0f, 2.6f, 2.6f);
        g.fillEllipse (r.getCentreX() + 1.5f, r.getY() + 2.0f, 2.2f, 2.2f);
    }

    const char* const kAbout =
        "Shroom is an EQ, a compressor and a transient shaper grown into one grid. The gills under the cap are eight bands (across) by the three phases of a hit (down): Attack, the first few milliseconds; Body, what follows; Tail, everything steady and what is left. "
        "Every square is one cell with a Gain and a Squeeze.\n\n"
        "Gain: drag a square up to raise that band during that phase, down to cut it. Raising the Attack of the highs is a snap; cutting the Tail of the low mids is a drier room. The response at each band's centre is the gain you see, to a fraction of a dB (the two end bands are shelves).\n\n"
        "Squeeze: shift-drag or right-drag a square. It works against that band's own recent level, so there is no threshold to set. Above 0 it compresses (100 % holds the band to its average: the gills draw close together), below 0 it expands (louder moments get louder, quieter ones quieter: the gills loosen and wave). Because it works per phase, compressing the attack of the lows is one square.\n\n"
        "Drag a row's name or a band's label to move the whole line; double-click a square, a name or a label to reset it. The wheel is gain (shift: squeeze).\n\n"
        "In the gear: Sense (how readily a sound counts as a hit), Attack Length, Body Length, Mix (parallel), Match Level (keeps the output as loud as the input so you judge the shaping and not the loudness), Output and Ceiling. With every square flat the sound passes untouched, and there is no crossover phase shift: it is a bank of ordinary EQ filters whose gains move with the phase of the hit.\n\n"
        "On the card: the ribbon across the cap is the gain being applied now, spores fall from the gills with each band's level, and the three bars at the foot show which phase of a hit the sound is in.";
}

juce::AudioProcessorEditor* ShroomTraits::createEditor (sk::SkProcessorBase& p)
{
    shroomPalette();
    return sk::rite::makeEditor<ShroomEditor> (static_cast<ShroomProcessor&> (p));
}

//==============================================================================
static constexpr float kGx0 = 104.0f, kGy0 = 118.0f, kCw = 45.0f, kCh = 62.0f;   // the gills (stage coordinates)
static constexpr float kCardW = 520.0f, kCardH = 420.0f;

ShroomStage::ShroomStage (ShroomProcessor& p) : Stage (p), typed (p) {}

juce::Rectangle<float> ShroomStage::cellRect (int phase, int band) const
{
    return { kGx0 + (float) band * kCw + 1.5f, kGy0 + (float) phase * kCh + 1.5f, kCw - 3.0f, kCh - 3.0f };
}

ShroomStage::Hit ShroomStage::hitTest (juce::Point<float> p) const
{
    Hit h;
    if (p.x >= kGx0 && p.x < kGx0 + kCw * kBands && p.y >= kGy0 && p.y < kGy0 + kCh * kPhases)
    { h.band = juce::jlimit (0, kBands - 1, (int) ((p.x - kGx0) / kCw)); h.phase = juce::jlimit (0, kPhases - 1, (int) ((p.y - kGy0) / kCh)); }
    else if (p.x >= 50.0f && p.x < kGx0 && p.y >= kGy0 && p.y < kGy0 + kCh * kPhases) { h.phase = juce::jlimit (0, kPhases - 1, (int) ((p.y - kGy0) / kCh)); h.rowLabel = true; }
    else if (p.y >= kGy0 + kCh * kPhases + 2.0f && p.y < kGy0 + kCh * kPhases + 22.0f && p.x >= kGx0 && p.x < kGx0 + kCw * kBands) { h.band = juce::jlimit (0, kBands - 1, (int) ((p.x - kGx0) / kCw)); h.colLabel = true; }
    return h;
}

void ShroomStage::stageMove (juce::Point<float> p)
{
    hover = hitTest (p);
    if (hover.phase >= 0 && hover.band >= 0)
    {
        const float g = param (cellParam (hover.phase, hover.band, fGain)), s = param (cellParam (hover.phase, hover.band, fSqueeze));
        hoverText = juce::String (kPhaseNames[hover.phase]) + " " + kBandNames[hover.band] + " Hz: " + (g >= 0 ? "+" : "") + juce::String (g, 1) + " dB, squeeze " + juce::String (juce::roundToInt (s)) + " %";
    }
    else if (hover.rowLabel) hoverText = juce::String (kPhaseNames[hover.phase]) + ": drag to move the whole row";
    else if (hover.colLabel) hoverText = juce::String (kBandNames[hover.band]) + " Hz: drag to move the whole column";
    else hoverText = {};
}

void ShroomStage::stageDown (juce::Point<float> p, const juce::MouseEvent& e)
{
    const Hit h = hitTest (p);
    dragY0 = p.y; dragging = false; dragLine = false;
    if (h.phase >= 0 && h.band >= 0)
    {
        const bool squeeze = e.mods.isShiftDown() || e.mods.isRightButtonDown();
        dragBegin (cellParam (h.phase, h.band, squeeze ? fSqueeze : fGain));
        dragRate = squeeze ? 1.2f : 0.2f;
        dragging = true;
    }
    else if (h.rowLabel || h.colLabel)
    {
        lineIdx.clear(); lineStart.clear();
        for (int k = 0; k < (h.rowLabel ? kBands : kPhases); ++k)
        {
            const int i = h.rowLabel ? cellParam (h.phase, k, fGain) : cellParam (k, h.band, fGain);
            lineIdx.push_back (i); lineStart.push_back (param (i));
            if (auto* pr = proc.state->getParameter (proc.info (i).id)) pr->beginChangeGesture();
        }
        dragRate = 0.2f; dragLine = true;
    }
}

void ShroomStage::stageDrag (juce::Point<float> p, const juce::MouseEvent&)
{
    const float delta = (dragY0 - p.y) * dragRate;
    if (dragging) dragSet (dragStartValue + delta);
    else if (dragLine)
        for (size_t k = 0; k < lineIdx.size(); ++k)
        {
            const auto& in = proc.info (lineIdx[k]);
            if (auto* pr = proc.state->getParameter (in.id)) pr->setValueNotifyingHost (pr->convertTo0to1 (juce::jlimit (in.lo, in.hi, lineStart[k] + delta)));
        }
}

void ShroomStage::endLine()
{
    for (int i : lineIdx) if (auto* pr = proc.state->getParameter (proc.info (i).id)) pr->endChangeGesture();
    lineIdx.clear(); lineStart.clear(); dragLine = false;
}

void ShroomStage::stageUp (juce::Point<float>, const juce::MouseEvent&)
{
    if (dragging) { dragEnd(); dragging = false; }
    if (dragLine) endLine();
}

void ShroomStage::stageWheel (juce::Point<float> p, const juce::MouseWheelDetails& w)
{
    const Hit h = hitTest (p);
    if (h.phase < 0 || h.band < 0) return;
    const bool sq = juce::ModifierKeys::currentModifiers.isShiftDown();
    const int i = cellParam (h.phase, h.band, sq ? fSqueeze : fGain);
    setParam (i, param (i) + w.deltaY * (sq ? 30.0f : 6.0f));
}

void ShroomStage::stageDouble (juce::Point<float> p)
{
    const Hit h = hitTest (p);
    if (h.phase >= 0 && h.band >= 0) { resetParam (cellParam (h.phase, h.band, fGain)); resetParam (cellParam (h.phase, h.band, fSqueeze)); }
    else if (h.rowLabel) for (int b = 0; b < kBands; ++b) { resetParam (cellParam (h.phase, b, fGain)); resetParam (cellParam (h.phase, b, fSqueeze)); }
    else if (h.colLabel) for (int ph = 0; ph < kPhases; ++ph) { resetParam (cellParam (ph, h.band, fGain)); resetParam (cellParam (ph, h.band, fSqueeze)); }
}

void ShroomStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    if (! haveView) return;
    for (int i = 0; i < kPhases; ++i) weightSm[(size_t) i] += (view.weight[(size_t) i] - weightSm[(size_t) i]) * 0.5f;
    for (int b = 0; b < kBands; ++b)
    {
        gainSm[(size_t) b] += (view.gain[(size_t) b] - gainSm[(size_t) b]) * 0.4f;
        levelSm[(size_t) b] += (view.level[(size_t) b] - levelSm[(size_t) b]) * 0.4f;
    }
}

void ShroomStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    if (! built)
    {
        built = true;
        card = sk::card::makeCard ((int) kCardW, (int) kCardH, pal().bg, kGold);
        shroom = sk::card::stipple ((int) art::W, (int) art::H, art::makeDots());
    }
    const auto& P = pal();
    const float t = (float) time;

    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));
    g.drawImageTransformed (shroom, juce::AffineTransform::scale (0.5f));

    // spores: they fall from the foot of each band's gills, more of them when the band is loud
    if (haveView)
    {
        for (int b = 0; b < kBands; ++b)
        {
            const float lv = levelSm[(size_t) b];
            if (lv > 0.05f && rnd() < lv * lv * 0.5f)
            {
                auto& sp = spores[(size_t) nextSpore]; nextSpore = (nextSpore + 1) % (int) spores.size();
                sp.x = kGx0 + ((float) b + 0.2f + 0.6f * rnd()) * kCw; sp.y = kGy0 + kCh * kPhases + 2.0f; sp.vy = 14.0f + 18.0f * rnd();
                sp.max = sp.life = 1.0f + 1.4f * rnd();
            }
        }
        for (auto& sp : spores)
        {
            if (sp.life <= 0.0f) continue;
            sp.life -= 1.0f / 30.0f; sp.y += sp.vy / 30.0f; sp.x += 5.0f * std::sin (sp.y * 0.12f + sp.x) / 30.0f;
            const float u = sp.life / sp.max;
            g.setColour (P.accent2.withAlpha (0.7f * std::min (1.0f, u * 2.0f)));
            g.fillEllipse (sp.x - 1.1f, sp.y - 1.1f, 2.2f, 2.2f);
        }
    }

    // the ribbon across the cap: the gain being applied now, across the bands (+/- 18 dB)
    {
        const float cy = 90.0f;
        g.setColour (P.line.withAlpha (0.6f)); g.drawLine (kGx0, cy, kGx0 + kCw * kBands, cy, 0.8f);
        juce::Path rb; bool first = true;
        for (int b = 0; b < kBands; ++b)
        {
            const float x = kGx0 + ((float) b + 0.5f) * kCw, gdb = haveView ? gainSm[(size_t) b] : 0.0f;
            const float y = cy - juce::jlimit (-18.0f, 18.0f, gdb) * (16.0f / 18.0f);
            if (first) { rb.startNewSubPath (x, y); first = false; } else rb.lineTo (x, y);
        }
        g.setColour (P.accent2.withAlpha (0.8f)); g.strokePath (rb, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved));
        for (int b = 0; b < kBands; ++b)
        {
            const float x = kGx0 + ((float) b + 0.5f) * kCw, gdb = haveView ? gainSm[(size_t) b] : 0.0f;
            const float y = cy - juce::jlimit (-18.0f, 18.0f, gdb) * (16.0f / 18.0f);
            g.setColour (gdb >= 0.0f ? P.accent : kRust); g.fillEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f);
        }
    }

    // the gills: one square per cell
    for (int ph = 0; ph < kPhases; ++ph)
        for (int b = 0; b < kBands; ++b)
        {
            const auto r = cellRect (ph, b);
            const float gain = param (cellParam (ph, b, fGain)), sq = param (cellParam (ph, b, fSqueeze)) * 0.01f;
            const float ga = std::min (1.0f, std::abs (gain) / 18.0f);
            const auto col = gain >= 0.0f ? P.accent : kRust;
            const float wgt = haveView ? weightSm[(size_t) ph] : 0.0f;
            const bool over = hover.phase == ph && hover.band == b;

            g.setColour (P.bg.withAlpha (0.92f)); g.fillRect (r);
            g.setColour (col.withAlpha (0.05f + 0.35f * ga)); g.fillRect (r.reduced (1.0f));
            // three faint rings across, like the growth lines of a cap
            g.setColour (P.ink.withAlpha (0.10f));
            for (int k = 1; k <= 3; ++k) g.drawLine (r.getX() + 2.0f, r.getY() + r.getHeight() * (float) k / 4.0f, r.getRight() - 2.0f, r.getY() + r.getHeight() * (float) k / 4.0f, 0.7f);
            // the gills: close together when it compresses, loose and wavy when it expands
            const int n = sq >= 0.0f ? 5 + juce::roundToInt (4.0f * sq) : juce::jmax (3, 5 - juce::roundToInt (2.0f * -sq));
            const float wave = sq < 0.0f ? 2.5f * -sq : 0.0f;
            g.setColour (col.withAlpha (0.28f + 0.6f * ga));
            for (int i = 0; i < n; ++i)
            {
                const float x = r.getX() + r.getWidth() * ((float) i + 0.5f) / (float) n;
                juce::Path th; th.startNewSubPath (x, r.getY() + 1.0f);
                for (float y = r.getY() + 1.0f; y <= r.getBottom() - 1.0f; y += 3.0f) th.lineTo (x + wave * std::sin (y * 0.3f + (float) i * 1.3f), y);
                g.strokePath (th, juce::PathStrokeType (0.8f + 0.9f * ga));
            }
            // the border: gold, brighter while this phase of a hit is playing and under the pointer
            g.setColour (kGold.withAlpha (0.30f + 0.55f * wgt + (over ? 0.25f : 0.0f)));
            g.drawRect (r, over ? 1.6f : 1.0f);
            if (over)
            {
                g.setColour (P.ink); g.setFont (mono (9.5f));
                g.drawText ((gain >= 0.0f ? "+" : "") + juce::String (gain, 1), r.withHeight (r.getHeight() * 0.5f), juce::Justification::centred, false);
                g.setColour (P.accent2.withAlpha (0.8f));
                g.drawText ("s " + juce::String (juce::roundToInt (sq * 100.0f)), r.withTrimmedTop (r.getHeight() * 0.5f), juce::Justification::centred, false);
            }
        }

    // the labels: phases down the left, bands under the gills
    g.setFont (cinzel (9.0f).withExtraKerningFactor (0.1f));
    for (int ph = 0; ph < kPhases; ++ph)
    {
        const bool on = (hover.rowLabel && hover.phase == ph);
        g.setColour (on ? P.ink : P.dim.withAlpha (0.6f + 0.4f * (haveView ? weightSm[(size_t) ph] : 0.0f)));
        g.drawText (juce::String (kPhaseNames[ph]).toUpperCase(), juce::Rectangle<float> (50.0f, kGy0 + (float) ph * kCh, kGx0 - 54.0f, kCh), juce::Justification::centredRight, false);
    }
    for (int b = 0; b < kBands; ++b)
    {
        const bool on = (hover.colLabel && hover.band == b);
        { const float bx = kGx0 + ((float) b + 0.5f) * kCw; g.setColour (P.bg.withAlpha (0.98f)); g.fillRoundedRectangle (bx - 18.0f, kGy0 + kCh * kPhases + 4.0f, 36.0f, 12.0f, 3.0f); }
        g.setColour (on ? P.ink : P.dim);
        g.drawText (kBandNames[b], juce::Rectangle<float> (kGx0 + (float) b * kCw, kGy0 + kCh * kPhases + 3.0f, kCw, 14.0f), juce::Justification::centred, false);
    }
    g.setColour (P.dim.withAlpha (0.55f)); g.setFont (cinzel (8.0f).withExtraKerningFactor (0.2f));
    g.drawText ("HZ", juce::Rectangle<float> (kGx0 + kCw * kBands + 4.0f, kGy0 + kCh * kPhases + 3.0f, 20.0f, 14.0f), juce::Justification::centredLeft, false);

    // where the sound is in a hit: three bars at the foot, left of the stem
    if (haveView)
        for (int ph = 0; ph < kPhases; ++ph)
        {
            const float x = 100.0f, y = 340.0f + (float) ph * 17.0f, w = 120.0f;
            g.setColour (P.dim); g.setFont (cinzel (8.0f).withExtraKerningFactor (0.15f));
            g.drawText (juce::String (kPhaseNames[ph]).toUpperCase(), juce::Rectangle<float> (50.0f, y - 3.0f, 46.0f, 11.0f), juce::Justification::centredRight, false);
            g.setColour (P.line.withAlpha (0.8f)); g.fillRect (x, y, w, 5.0f);
            g.setColour (P.accent.withAlpha (0.9f)); g.fillRect (x, y, w * juce::jlimit (0.0f, 1.0f, weightSm[(size_t) ph]), 5.0f);
        }
}

//==============================================================================
ShroomEditor::ShroomEditor (ShroomProcessor& p)
    : Editor (p, { "Shroom", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);
    button ("RESET", [this] { resetAll(); })->setTooltip ("Flatten every gill: every gain and squeeze back to 0.");

    setting (pSense, "Sense");
    setting (pAtkLen, "Attack length");
    setting (pBodyLen, "Body length");
    setting (pMix, "Mix");
    setting (pMatch, "Match level");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
}

void ShroomEditor::resetAll()
{
    for (int i = 0; i < kCells * 2; ++i)
        if (auto* prm = typed.state->getParameter (typed.info (i).id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->getDefaultValue());
            prm->endChangeGesture();
        }
}

void ShroomEditor::tick() {}

void ShroomEditor::status (juce::String& s)
{
    if (stage.hoverText.isNotEmpty()) { s = stage.hoverText; return; }
    if (! stage.haveView) { s = "Drag a square for its gain, shift-drag for its squeeze"; return; }
    const auto& w = stage.view.weight;
    s = "Attack " + juce::String (juce::roundToInt (w[0] * 100.0f)) + " %   .   Body " + juce::String (juce::roundToInt (w[1] * 100.0f)) + " %   .   Tail " + juce::String (juce::roundToInt (w[2] * 100.0f)) + " %";
}
