#include "LoomEditor.h"
#include <algorithm>
#include <cmath>

using namespace lom;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    // an old black card: cream text, verdigris for what is raised, rust for what is cut, worn gold for the border
    const juce::Colour kGold (0xffb9a56b), kRust (0xffb0664a);

    void loomPalette()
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

    // the little mark beside the title: a loom (a frame, three warp threads, a weft)
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        g.drawRect (r, 1.4f);
        for (int i = 1; i <= 3; ++i) { const float x = r.getX() + r.getWidth() * (float) i / 4.0f; g.drawLine (x, r.getY(), x, r.getBottom(), 1.0f); }
        juce::Path w; w.startNewSubPath (r.getX(), r.getCentreY()); w.lineTo (r.getX() + r.getWidth() * 0.3f, r.getCentreY() - 2.0f);
        w.lineTo (r.getX() + r.getWidth() * 0.6f, r.getCentreY() + 2.0f); w.lineTo (r.getRight(), r.getCentreY());
        g.strokePath (w, juce::PathStrokeType (1.3f));
    }

    const char* const kAbout =
        "Loom is an EQ, a compressor and a transient shaper woven into one grid. The cloth on the card is eight bands (across) by the three phases of a hit (down): Attack, the first few milliseconds; Body, what follows; Tail, everything steady and what is left. "
        "Every square is one cell with a Gain and a Squeeze.\n\n"
        "Gain: drag a square up to raise that band during that phase, down to cut it. Raising the Attack of the highs is a snap; cutting the Tail of the low mids is a drier room. The response at each band's centre is the gain you see, to a fraction of a dB (the two end bands are shelves).\n\n"
        "Squeeze: shift-drag or right-drag a square. It works against that band's own recent level, so there is no threshold to set. Above 0 it compresses (100 % holds the band to its average: the weave draws tight), below 0 it expands (louder moments get louder, quieter ones quieter: the weave loosens). Because it works per phase, compressing the attack of the lows is one square.\n\n"
        "Drag a row's name or a band's label to move the whole line; double-click a square, a name or a label to reset it. The wheel is gain (shift: squeeze).\n\n"
        "In the gear: Sense (how readily a sound counts as a hit), Attack Length, Body Length, Mix (parallel), Match Level (keeps the output as loud as the input so you judge the shaping and not the loudness), Output and Ceiling. With every square flat the sound passes untouched, and there is no crossover phase shift: it is a bank of ordinary EQ filters whose gains move with the phase of the hit.\n\n"
        "On the card: the warp threads tremble with each band's level, the ribbon above the cloth is the gain being applied now, and the three bars below show which phase of a hit the sound is in.";
}

juce::AudioProcessorEditor* LoomTraits::createEditor (sk::SkProcessorBase& p)
{
    loomPalette();
    return sk::rite::makeEditor<LoomEditor> (static_cast<LoomProcessor&> (p));
}

//==============================================================================
static constexpr float kGx0 = 104.0f, kGy0 = 118.0f, kCw = 45.0f, kCh = 62.0f;   // the cloth (stage coordinates)
static constexpr float kCardW = 520.0f, kCardH = 420.0f;

LoomStage::LoomStage (LoomProcessor& p) : Stage (p), typed (p) {}

juce::Rectangle<float> LoomStage::cellRect (int phase, int band) const
{
    return { kGx0 + (float) band * kCw + 1.5f, kGy0 + (float) phase * kCh + 1.5f, kCw - 3.0f, kCh - 3.0f };
}

LoomStage::Hit LoomStage::hitTest (juce::Point<float> p) const
{
    Hit h;
    if (p.x >= kGx0 && p.x < kGx0 + kCw * kBands && p.y >= kGy0 && p.y < kGy0 + kCh * kPhases)
    { h.band = juce::jlimit (0, kBands - 1, (int) ((p.x - kGx0) / kCw)); h.phase = juce::jlimit (0, kPhases - 1, (int) ((p.y - kGy0) / kCh)); }
    else if (p.x >= 50.0f && p.x < kGx0 && p.y >= kGy0 && p.y < kGy0 + kCh * kPhases) { h.phase = juce::jlimit (0, kPhases - 1, (int) ((p.y - kGy0) / kCh)); h.rowLabel = true; }
    else if (p.y >= kGy0 + kCh * kPhases + 2.0f && p.y < kGy0 + kCh * kPhases + 22.0f && p.x >= kGx0 && p.x < kGx0 + kCw * kBands) { h.band = juce::jlimit (0, kBands - 1, (int) ((p.x - kGx0) / kCw)); h.colLabel = true; }
    return h;
}

void LoomStage::stageMove (juce::Point<float> p)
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

void LoomStage::stageDown (juce::Point<float> p, const juce::MouseEvent& e)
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

void LoomStage::stageDrag (juce::Point<float> p, const juce::MouseEvent&)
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

void LoomStage::endLine()
{
    for (int i : lineIdx) if (auto* pr = proc.state->getParameter (proc.info (i).id)) pr->endChangeGesture();
    lineIdx.clear(); lineStart.clear(); dragLine = false;
}

void LoomStage::stageUp (juce::Point<float>, const juce::MouseEvent&)
{
    if (dragging) { dragEnd(); dragging = false; }
    if (dragLine) endLine();
}

void LoomStage::stageWheel (juce::Point<float> p, const juce::MouseWheelDetails& w)
{
    const Hit h = hitTest (p);
    if (h.phase < 0 || h.band < 0) return;
    const bool sq = juce::ModifierKeys::currentModifiers.isShiftDown();
    const int i = cellParam (h.phase, h.band, sq ? fSqueeze : fGain);
    setParam (i, param (i) + w.deltaY * (sq ? 30.0f : 6.0f));
}

void LoomStage::stageDouble (juce::Point<float> p)
{
    const Hit h = hitTest (p);
    if (h.phase >= 0 && h.band >= 0) { resetParam (cellParam (h.phase, h.band, fGain)); resetParam (cellParam (h.phase, h.band, fSqueeze)); }
    else if (h.rowLabel) for (int b = 0; b < kBands; ++b) { resetParam (cellParam (h.phase, b, fGain)); resetParam (cellParam (h.phase, b, fSqueeze)); }
    else if (h.colLabel) for (int ph = 0; ph < kPhases; ++ph) { resetParam (cellParam (ph, h.band, fGain)); resetParam (cellParam (ph, h.band, fSqueeze)); }
}

void LoomStage::update (float)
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

void LoomStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    if (! built)
    {
        built = true;
        card = sk::card::makeCard ((int) kCardW, (int) kCardH, pal().bg, kGold);
        frame = sk::card::stipple ((int) art::W, (int) art::H, art::makeDots());
    }
    const auto& P = pal();
    const float t = (float) time;

    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));
    g.drawImageTransformed (frame, juce::AffineTransform::scale (0.5f));

    // the warp: a thread down every band, trembling with its level above and below the cloth
    for (int b = 0; b < kBands; ++b)
    {
        const float x = kGx0 + ((float) b + 0.5f) * kCw, lv = haveView ? levelSm[(size_t) b] : 0.0f;
        const float amp = 0.4f + 2.6f * lv * lv;
        g.setColour (P.accent.withAlpha (0.25f + 0.4f * lv));
        for (int seg = 0; seg < 2; ++seg)
        {
            const float y0 = seg == 0 ? 70.0f : kGy0 + kCh * kPhases, y1 = seg == 0 ? kGy0 : 372.0f;
            juce::Path th; th.startNewSubPath (x, y0);
            for (float y = y0; y <= y1; y += 4.0f) th.lineTo (x + amp * std::sin (y * 0.11f + t * (3.0f + (float) b * 0.7f) + (float) b), y);
            g.strokePath (th, juce::PathStrokeType (0.9f));
        }
    }

    // the ribbon: the gain being applied now, across the bands (+/- 18 dB)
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

    // the cloth: one woven square per cell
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
            // the weft: three faint threads across
            g.setColour (P.ink.withAlpha (0.10f));
            for (int k = 1; k <= 3; ++k) g.drawLine (r.getX() + 2.0f, r.getY() + r.getHeight() * (float) k / 4.0f, r.getRight() - 2.0f, r.getY() + r.getHeight() * (float) k / 4.0f, 0.7f);
            // the warp: tight when it compresses, loose and wavy when it expands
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

    // the labels: phases down the left, bands under the cloth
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
        g.setColour (on ? P.ink : P.dim);
        g.drawText (kBandNames[b], juce::Rectangle<float> (kGx0 + (float) b * kCw, kGy0 + kCh * kPhases + 3.0f, kCw, 14.0f), juce::Justification::centred, false);
    }
    g.setColour (P.dim.withAlpha (0.55f)); g.setFont (cinzel (8.0f).withExtraKerningFactor (0.2f));
    g.drawText ("HZ", juce::Rectangle<float> (kGx0 + kCw * kBands + 4.0f, kGy0 + kCh * kPhases + 3.0f, 20.0f, 14.0f), juce::Justification::centredLeft, false);

    // where the sound is in a hit: three bars under the cloth
    if (haveView)
        for (int ph = 0; ph < kPhases; ++ph)
        {
            const float x = kGx0 + (float) ph * 125.0f, y = 350.0f, w = 110.0f;
            g.setColour (P.line.withAlpha (0.8f)); g.fillRect (x, y, w, 6.0f);
            g.setColour (P.accent.withAlpha (0.9f)); g.fillRect (x, y, w * juce::jlimit (0.0f, 1.0f, weightSm[(size_t) ph]), 6.0f);
            g.setColour (P.dim); g.setFont (cinzel (8.0f).withExtraKerningFactor (0.15f));
            g.drawText (juce::String (kPhaseNames[ph]).toUpperCase(), juce::Rectangle<float> (x, y - 12.0f, w, 11.0f), juce::Justification::centredLeft, false);
        }
}

//==============================================================================
LoomEditor::LoomEditor (LoomProcessor& p)
    : Editor (p, { "Loom", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);
    button ("RESET", [this] { resetAll(); })->setTooltip ("Flatten the whole cloth: every gain and squeeze back to 0.");

    setting (pSense, "Sense");
    setting (pAtkLen, "Attack length");
    setting (pBodyLen, "Body length");
    setting (pMix, "Mix");
    setting (pMatch, "Match level");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
}

void LoomEditor::resetAll()
{
    for (int i = 0; i < kCells * 2; ++i)
        if (auto* prm = typed.state->getParameter (typed.info (i).id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->getDefaultValue());
            prm->endChangeGesture();
        }
}

void LoomEditor::tick() {}

void LoomEditor::status (juce::String& s)
{
    if (stage.hoverText.isNotEmpty()) { s = stage.hoverText; return; }
    if (! stage.haveView) { s = "Drag a square for its gain, shift-drag for its squeeze"; return; }
    const auto& w = stage.view.weight;
    s = "Attack " + juce::String (juce::roundToInt (w[0] * 100.0f)) + " %   .   Body " + juce::String (juce::roundToInt (w[1] * 100.0f)) + " %   .   Tail " + juce::String (juce::roundToInt (w[2] * 100.0f)) + " %";
}
