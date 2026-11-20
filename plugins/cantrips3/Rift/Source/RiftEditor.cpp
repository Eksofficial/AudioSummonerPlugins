#include "RiftEditor.h"
#include <algorithm>
#include <cmath>

using namespace rft;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    // an old black card: cream text, gold for what is widened, rust for what is narrowed and for the Ward
    const juce::Colour kGold (0xffb9a56b), kRust (0xffb0664a), kBright (0xfff0d890);

    void riftPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff0b0a08);
        P.panel = juce::Colour (0xff17140d);
        P.line = juce::Colour (0xff4f4630);
        P.ink = juce::Colour (0xfff0e3c4);
        P.dim = juce::Colour (0xffa39a7c);
        P.accent = juce::Colour (0xffd9b45a);
        P.accent2 = juce::Colour (0xfff0e3c4);
        P.glow = juce::Colour (0xffefd58c);
    }

    // the little mark beside the title: a crack with two halves
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        juce::Path crack;
        crack.startNewSubPath (r.getCentreX() + 1.0f, r.getY());
        crack.lineTo (r.getCentreX() - 2.5f, r.getY() + r.getHeight() * 0.35f);
        crack.lineTo (r.getCentreX() + 2.0f, r.getY() + r.getHeight() * 0.62f);
        crack.lineTo (r.getCentreX() - 1.0f, r.getBottom());
        g.strokePath (crack, juce::PathStrokeType (1.5f));
        g.drawLine (r.getX(), r.getCentreY(), r.getX() + 3.5f, r.getCentreY(), 1.0f);
        g.drawLine (r.getRight() - 3.5f, r.getCentreY(), r.getRight(), r.getCentreY(), 1.0f);
    }

    const char* const kAbout =
        "Rift is a width tool. A crack runs down the card: the mono axis. The scope above is a phase scope: a mono sound is a vertical line, a wide one is a cloud, and the crack glows and opens as the sound spreads.\n\n"
        "Width curve: eight bars, one per band (100 Hz to 12 kHz). 100 % (the line across) leaves a band as it is, 0 % makes it mono, 200 % doubles its side. Drag a bar up to widen that band and down to narrow it; drag sideways to paint across several bands; double-click a bar to reset it; the wheel nudges it. Keep the bass narrow and open the highs. The dot on each bar is the width that band has right now.\n\n"
        "Span (left, top): scales the whole curve. Anchor (left, below): keeps the middle still. The more centred the sound is right now (dialogue, a lead, a kick), the less the curve may move it, while the wide parts around it still open fully.\n\n"
        "Conjure (right, top): makes width from a sound that has none. It engages on a mono or nearly mono input (a lone voice, a mono ambience): a decorrelated copy of the middle (a slow seeded drift and all-pass smear, nothing under 250 Hz) is added to the sides. The mono sum does not change. A sound that is already wide is left alone.\n\n"
        "Ward (right, below): the mono safety. The widening is held back whenever the fold-down to mono would lose more than the dial says (3 dB is a safe start), and never below the width the sound arrived with. Click WARD to switch it off. At the foot, FOLD-DOWN shows what a mono speaker is losing right now, and CORRELATION runs from +1 (mono) to -1 (out of phase).\n\n"
        "Match Level (in the gear, on by default) keeps the output as loud as the input while you widen, so you hear width and not extra level or brightness. MONO CHECK plays the sound as a mono speaker would hear it (presets never touch it). With every band at 100 % and Conjure off the sound passes untouched. A look-ahead limiter at the Ceiling follows (1.5 ms).";
}

juce::AudioProcessorEditor* RiftTraits::createEditor (sk::SkProcessorBase& p)
{
    riftPalette();
    return sk::rite::makeEditor<RiftEditor> (static_cast<RiftProcessor&> (p));
}

//==============================================================================
static constexpr float kCardW = 520.0f, kCardH = 420.0f;
static constexpr float kScx = 260.0f, kScy = 118.0f, kScR = 84.0f;                 // the scope
static constexpr float kGx0 = 72.0f, kCw = 47.0f, kGy0 = 238.0f, kGy1 = 352.0f;   // the curve: left edge, column width, top (300 %) and foot (0 %)
static constexpr float kMaxW = 300.0f;
struct DialPos { float x, y; int param; const char* label; };
static constexpr DialPos kDials[4] = { { 94.0f, 88.0f, pSpan, "SPAN" }, { 94.0f, 166.0f, pAnchor, "ANCHOR" }, { 426.0f, 88.0f, pConjure, "CONJURE" }, { 426.0f, 166.0f, pWardDb, "WARD" } };
static constexpr float kDialR = 23.0f;

static float yOf (float widthPct) { return kGy1 - (kGy1 - kGy0) * widthPct / kMaxW; }

RiftStage::RiftStage (RiftProcessor& p) : Stage (p), typed (p)
{
    widthSm.fill (1.0f);
    for (auto& t : trailX) t.fill (0.0f);
    for (auto& t : trailY) t.fill (0.0f);
}

float RiftStage::barValue (float y) const
{
    float v = kMaxW * (kGy1 - y) / (kGy1 - kGy0);
    v = juce::jlimit (0.0f, kMaxW, v);
    if (std::abs (v - 100.0f) < 4.0f) v = 100.0f;      // the 100 % line pulls
    return std::round (v);
}

RiftStage::Hit RiftStage::hitTest (juce::Point<float> p) const
{
    Hit h;
    if (p.x >= kGx0 && p.x < kGx0 + kCw * kBands && p.y >= kGy0 - 8.0f && p.y < kGy1 + 22.0f)
    { h.kind = kBar; h.idx = juce::jlimit (0, kBands - 1, (int) ((p.x - kGx0) / kCw)); return h; }
    for (int i = 0; i < 4; ++i)
    {
        if (std::hypot (p.x - kDials[i].x, p.y - kDials[i].y) < kDialR + 6.0f) { h.kind = kDial; h.idx = i; return h; }
        if (i == 3 && std::abs (p.x - kDials[i].x) < 30.0f && p.y > kDials[i].y + kDialR + 2.0f && p.y < kDials[i].y + kDialR + 20.0f) { h.kind = kWardLabel; h.idx = i; return h; }
    }
    if (std::hypot (p.x - kScx, p.y - kScy) < kScR) { h.kind = kScope; return h; }
    if (p.y >= 380.0f && p.y < 402.0f && p.x >= kGx0 && p.x < 280.0f) { h.kind = kMeterFold; return h; }
    if (p.y >= 380.0f && p.y < 402.0f && p.x >= 280.0f && p.x < 460.0f) { h.kind = kMeterCorr; return h; }
    return h;
}

juce::String RiftStage::getTooltip()
{
    switch (hover.kind)
    {
        case kBar: return help (pW0 + hover.idx);
        case kDial: return help (kDials[hover.idx].param);
        case kWardLabel: return "Click to switch the Ward on or off. " + juce::String (help (pWard));
        case kScope: return "Phase scope: the left and right samples as light. A mono sound is a vertical line, a wide one a cloud. The crack down the middle opens and glows with the width.";
        case kMeterFold: return "Mono loss: how much quieter the sound gets when a mono speaker adds left and right (dB below the stereo power). The Ward keeps it from growing past its limit.";
        case kMeterCorr: return "Correlation between left and right: +1 is mono, 0 is wide, below 0 is out of phase (it cancels on a mono speaker).";
        default: return {};
    }
}

void RiftStage::stageMove (juce::Point<float> p)
{
    hover = hitTest (p);
    if (hover.kind == kBar)
    {
        const float w = param (pW0 + hover.idx);
        hoverText = juce::String (kBandNames[hover.idx]) + " Hz: " + juce::String (juce::roundToInt (w)) + " % wide"
                  + (haveView ? ", now " + juce::String (juce::roundToInt (view.widthNow[(size_t) hover.idx] * 100.0f)) + " %" : juce::String());
    }
    else if (hover.kind == kDial)
    {
        const auto& in = typed.info (kDials[hover.idx].param);
        hoverText = juce::String (in.name) + ": " + juce::String (param (kDials[hover.idx].param), in.decimals) + " " + in.unit + "  (drag, double-click resets)";
    }
    else if (hover.kind == kWardLabel) hoverText = "Click to switch the Ward on or off";
    else hoverText = {};
}

void RiftStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    const Hit h = hitTest (p);
    dragBar = dragDial = -1;
    if (h.kind == kBar) { dragBar = h.idx; dragBegin (pW0 + h.idx); dragSet (barValue (p.y)); }
    else if (h.kind == kDial) { dragDial = h.idx; dragBegin (kDials[h.idx].param); dragY0 = p.y; }
    else if (h.kind == kWardLabel) setParam (pWard, param (pWard) > 0.5f ? 0.0f : 1.0f);
}

void RiftStage::stageDrag (juce::Point<float> p, const juce::MouseEvent&)
{
    if (dragBar >= 0)
    {
        const int col = juce::jlimit (0, kBands - 1, (int) ((p.x - kGx0) / kCw));
        if (col != dragBar) { dragEnd(); dragBar = col; dragBegin (pW0 + col); }
        dragSet (barValue (p.y));
    }
    else if (dragDial >= 0)
    {
        const auto& in = typed.info (kDials[dragDial].param);
        dragSet (dragStartValue + (dragY0 - p.y) * (in.hi - in.lo) / 170.0f);
    }
}

void RiftStage::stageUp (juce::Point<float>, const juce::MouseEvent&)
{
    if (dragBar >= 0 || dragDial >= 0) dragEnd();
    dragBar = dragDial = -1;
}

void RiftStage::stageWheel (juce::Point<float> p, const juce::MouseWheelDetails& w)
{
    const Hit h = hitTest (p);
    if (h.kind == kBar) setParam (pW0 + h.idx, param (pW0 + h.idx) + w.deltaY * 60.0f);
    else if (h.kind == kDial) { const auto& in = typed.info (kDials[h.idx].param); setParam (kDials[h.idx].param, param (kDials[h.idx].param) + w.deltaY * (in.hi - in.lo) * 0.3f); }
}

void RiftStage::stageDouble (juce::Point<float> p)
{
    const Hit h = hitTest (p);
    if (h.kind == kBar) resetParam (pW0 + h.idx);
    else if (h.kind == kDial) resetParam (kDials[h.idx].param);
}

void RiftStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    if (! haveView) return;
    for (int b = 0; b < kBands; ++b) widthSm[(size_t) b] += (view.widthNow[(size_t) b] - widthSm[(size_t) b]) * 0.4f;
    corrSm += (view.corr - corrSm) * 0.3f;
    foldSm += (view.foldLossDb - foldSm) * 0.3f;
    wardSm += (view.wardGain - wardSm) * 0.4f;
    conjSm += (view.conjure - conjSm) * 0.2f;
    centreSm += (view.centre - centreSm) * 0.2f;
    // the scope's own gain: the loudest recent point fills about 80 % of the ring
    float pk = 0.02f;
    for (int i = 0; i < kScope; ++i) pk = std::max (pk, std::max (std::abs (view.sl[(size_t) i]), std::abs (view.sr[(size_t) i])));
    const float target = juce::jlimit (0.8f, 40.0f, 0.8f / pk);
    gainSm += (target - gainSm) * (target < gainSm ? 0.5f : 0.03f);
    // the width the sound has: how much of the scope's energy is in the sides
    float em = 0.0f, es = 0.0f;
    for (int i = 0; i < kScope; ++i) { const float m = 0.5f * (view.sl[(size_t) i] + view.sr[(size_t) i]), s = 0.5f * (view.sl[(size_t) i] - view.sr[(size_t) i]); em += m * m; es += s * s; }
    wideSm += ((es / (em + es + 1.0e-9f)) - wideSm) * 0.2f;
    trailAge = (trailAge + 1) % 3;
    for (int i = 0; i < kScope; ++i)
    {
        const float l = view.sl[(size_t) i] * gainSm, r = view.sr[(size_t) i] * gainSm;
        trailX[(size_t) trailAge][(size_t) i] = (r - l) * 0.7071f;
        trailY[(size_t) trailAge][(size_t) i] = (l + r) * 0.7071f;
    }
}

void RiftStage::dial (juce::Graphics& g, int which, float t)
{
    const auto& P = sk::rite::pal();
    const auto& d = kDials[which];
    const auto& in = typed.info (d.param);
    const float v = param (d.param), n = juce::jlimit (0.0f, 1.0f, (v - in.lo) / (in.hi - in.lo));
    const float a0 = kPi * 0.75f, a1 = kPi * 2.25f, av = a0 + (a1 - a0) * n;
    const bool hot = hover.kind == kDial && hover.idx == which;
    const bool off = which == 3 && param (pWard) < 0.5f;
    g.setColour (P.bg.withAlpha (0.9f)); g.fillEllipse (d.x - kDialR, d.y - kDialR, kDialR * 2.0f, kDialR * 2.0f);
    juce::Path track; track.addCentredArc (d.x, d.y, kDialR - 3.0f, kDialR - 3.0f, 0.0f, a0, a1, true);
    g.setColour (P.line); g.strokePath (track, juce::PathStrokeType (2.0f));
    juce::Path val; val.addCentredArc (d.x, d.y, kDialR - 3.0f, kDialR - 3.0f, 0.0f, a0, av, true);
    g.setColour (off ? P.dim.withAlpha (0.4f) : (which == 3 ? kRust : P.accent).withAlpha (hot ? 1.0f : 0.9f)); g.strokePath (val, juce::PathStrokeType (2.6f));
    g.setColour (kGold.withAlpha (0.7f)); g.drawEllipse (d.x - kDialR, d.y - kDialR, kDialR * 2.0f, kDialR * 2.0f, 1.0f);
    // the value, inside
    g.setColour (off ? P.dim : P.ink); g.setFont (sk::rite::cinzel (9.0f));
    const juce::String vt = off ? juce::String ("OFF") : (which == 3 ? juce::String (v, 1) : juce::String (juce::roundToInt (v)) + "%");
    g.drawText (vt, juce::Rectangle<float> (d.x - kDialR, d.y - 7.0f, kDialR * 2.0f, 14.0f), juce::Justification::centred, false);
    g.setColour ((hover.kind == kWardLabel && which == 3 ? P.ink : P.dim)); g.setFont (sk::rite::cinzel (8.0f).withExtraKerningFactor (0.2f));
    g.drawText (d.label, juce::Rectangle<float> (d.x - 34.0f, d.y + kDialR + 3.0f, 68.0f, 12.0f), juce::Justification::centred, false);
    if (which == 2 && conjSm > 0.02f) { g.setColour (P.glow.withAlpha (0.35f * conjSm)); g.drawEllipse (d.x - kDialR - 3.0f, d.y - kDialR - 3.0f, kDialR * 2.0f + 6.0f, kDialR * 2.0f + 6.0f, 1.4f); }
    if (which == 3 && haveView && wardSm < 0.97f) { g.setColour (kRust.withAlpha (juce::jlimit (0.0f, 0.8f, (1.0f - wardSm) * 3.0f))); g.drawEllipse (d.x - kDialR - 3.0f, d.y - kDialR - 3.0f, kDialR * 2.0f + 6.0f, kDialR * 2.0f + 6.0f, 1.6f); }
    (void) t;
}

void RiftStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    if (! built) { built = true; card = sk::card::makeCard ((int) kCardW, (int) kCardH, pal().bg, kGold); }
    const auto& P = pal();
    const float t = (float) time;
    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));

    // ---- the scope in its ring, and the crack
    const float open = haveView ? juce::jlimit (0.0f, 1.0f, wideSm * 1.6f) : 0.0f;
    g.setColour (P.line.withAlpha (0.8f)); g.drawEllipse (kScx - kScR, kScy - kScR, kScR * 2.0f, kScR * 2.0f, 1.0f);
    g.setColour (P.line.withAlpha (0.45f)); g.drawEllipse (kScx - kScR * 0.5f, kScy - kScR * 0.5f, kScR, kScR, 1.0f);
    g.drawLine (kScx - kScR, kScy, kScx + kScR, kScy, 1.0f);
    g.setColour (P.dim.withAlpha (0.6f)); g.setFont (cinzel (8.0f));
    g.drawText ("L", juce::Rectangle<float> (kScx - kScR * 0.71f - 14.0f, kScy - kScR * 0.71f - 14.0f, 14.0f, 12.0f), juce::Justification::centred, false);
    g.drawText ("R", juce::Rectangle<float> (kScx + kScR * 0.71f, kScy - kScR * 0.71f - 14.0f, 14.0f, 12.0f), juce::Justification::centred, false);
    {   // the crack: a jagged line down the mono axis; it opens and glows with the width
        juce::Path crack; const int n = 12; const float h = kScR * 2.0f - 6.0f;
        for (int i = 0; i <= n; ++i)
        {
            const float y = kScy - h * 0.5f + h * (float) i / (float) n;
            const float jag = ((i % 2 == 0) ? 1.0f : -1.0f) * (2.0f + 3.0f * std::sin ((float) i * 2.3f)) * (0.4f + open);
            const float x = kScx + jag;
            if (i == 0) crack.startNewSubPath (x, y); else crack.lineTo (x, y);
        }
        g.setColour (P.glow.withAlpha (0.10f + 0.25f * open)); g.strokePath (crack, juce::PathStrokeType (6.0f + 8.0f * open, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (kBright.withAlpha (0.55f + 0.35f * open)); g.strokePath (crack, juce::PathStrokeType (1.1f));
    }
    if (haveView)
    {
        for (int f = 2; f >= 0; --f)
        {
            const int idx = (trailAge - f + 3) % 3;
            const float a = f == 0 ? 0.85f : (f == 1 ? 0.35f : 0.15f);
            g.setColour (P.accent.withAlpha (a));
            for (int i = 0; i < kScope; ++i)
            {
                const float x = kScx + trailX[(size_t) idx][(size_t) i] * kScR, y = kScy - trailY[(size_t) idx][(size_t) i] * kScR;
                if (std::hypot (x - kScx, y - kScy) > kScR - 1.0f) continue;
                g.fillRect (x - 0.8f, y - 0.8f, 1.6f, 1.6f);
            }
        }
        if (wardSm < 0.97f) { g.setColour (kRust.withAlpha (juce::jlimit (0.0f, 0.6f, (1.0f - wardSm) * 3.0f))); g.drawEllipse (kScx - kScR - 2.0f, kScy - kScR - 2.0f, kScR * 2.0f + 4.0f, kScR * 2.0f + 4.0f, 2.0f); }
    }
    for (int i = 0; i < 4; ++i) dial (g, i, t);
    if (param (pMono) > 0.5f)
    {
        g.setColour (P.ink); g.setFont (cinzel (9.0f).withExtraKerningFactor (0.2f));
        g.drawText ("MONO CHECK", juce::Rectangle<float> (kScx - 60.0f, kScy + kScR + 4.0f, 120.0f, 12.0f), juce::Justification::centred, false);
    }

    // ---- the curve
    g.setColour (P.dim); g.setFont (cinzel (8.0f).withExtraKerningFactor (0.25f));
    g.drawText ("WIDTH BY FREQUENCY", juce::Rectangle<float> (kGx0, kGy0 - 20.0f, kCw * kBands, 12.0f), juce::Justification::centred, false);
    const float x1 = kGx0 + kCw * kBands, y100 = yOf (100.0f);
    g.setColour (P.line.withAlpha (0.5f));
    for (float w : { 0.0f, 200.0f, 300.0f }) g.drawHorizontalLine ((int) yOf (w), kGx0, x1);
    g.setColour (kGold.withAlpha (0.85f)); g.drawHorizontalLine ((int) y100, kGx0, x1);
    g.setColour (P.dim.withAlpha (0.7f)); g.setFont (cinzel (7.5f));
    g.drawText ("100 %", juce::Rectangle<float> (kGx0 - 40.0f, y100 - 6.0f, 36.0f, 12.0f), juce::Justification::centredRight, false);
    g.drawText ("0", juce::Rectangle<float> (kGx0 - 40.0f, yOf (0.0f) - 6.0f, 36.0f, 12.0f), juce::Justification::centredRight, false);
    g.drawText ("300", juce::Rectangle<float> (kGx0 - 40.0f, yOf (300.0f) - 6.0f, 36.0f, 12.0f), juce::Justification::centredRight, false);

    juce::Path curve;
    for (int b = 0; b < kBands; ++b)
    {
        const float w = param (pW0 + b), yv = yOf (w), cx = kGx0 + ((float) b + 0.5f) * kCw;
        const bool hot = (hover.kind == kBar && hover.idx == b) || dragBar == b;
        const bool wide = w >= 100.0f;
        const auto col = wide ? P.accent : kRust;
        const float top = std::min (yv, y100), bot = std::max (yv, y100);
        g.setColour (col.withAlpha (hot ? 0.55f : 0.34f)); g.fillRect (cx - kCw * 0.5f + 5.0f, top, kCw - 10.0f, std::max (1.0f, bot - top));
        g.setColour (col.withAlpha (hot ? 1.0f : 0.85f)); g.fillRect (cx - kCw * 0.5f + 5.0f, yv - 1.0f, kCw - 10.0f, 2.0f);
        if (haveView)   // the width this band has now
        {
            const float yn = yOf (widthSm[(size_t) b] * 100.0f);
            g.setColour (P.ink.withAlpha (0.9f)); g.fillEllipse (cx - 2.5f, yn - 2.5f, 5.0f, 5.0f);
        }
        if (b == 0) curve.startNewSubPath (cx, yv); else curve.lineTo (cx, yv);
        g.setColour (hot ? P.ink : P.dim); g.setFont (cinzel (8.0f));
        g.drawText (kBandNames[b], juce::Rectangle<float> (kGx0 + (float) b * kCw, kGy1 + 4.0f, kCw, 12.0f), juce::Justification::centred, false);
    }
    g.setColour (kBright.withAlpha (0.55f)); g.strokePath (curve, juce::PathStrokeType (1.1f, juce::PathStrokeType::curved));
    g.setColour (P.dim.withAlpha (0.55f)); g.setFont (cinzel (8.0f).withExtraKerningFactor (0.15f));
    g.drawText ("HZ", juce::Rectangle<float> (x1 + 4.0f, kGy1 + 4.0f, 20.0f, 12.0f), juce::Justification::centredLeft, false);

    // ---- the foot: what a mono speaker loses, and the correlation
    const float my = 386.0f;
    g.setColour (P.dim); g.setFont (cinzel (8.0f).withExtraKerningFactor (0.1f));
    g.drawText ("MONO LOSS", juce::Rectangle<float> (kGx0, my, 68.0f, 14.0f), juce::Justification::centredLeft, false);
    g.drawText ("CORR", juce::Rectangle<float> (292.0f, my, 34.0f, 14.0f), juce::Justification::centredLeft, false);
    {
        const float bx = kGx0 + 72.0f, bw = 86.0f, by = my + 5.0f;
        g.setColour (P.line.withAlpha (0.8f)); g.fillRect (bx, by, bw, 5.0f);
        const float loss = haveView ? juce::jlimit (0.0f, 12.0f, -foldSm) : 0.0f;
        g.setColour ((loss > 3.0f ? kRust : P.accent).withAlpha (0.9f)); g.fillRect (bx, by, bw * loss / 12.0f, 5.0f);
        g.setColour (P.ink); g.setFont (cinzel (8.0f));
        g.drawText ((haveView ? "-" + juce::String (loss, 1) : juce::String ("-")) + " dB", juce::Rectangle<float> (bx + bw + 6.0f, my, 52.0f, 14.0f), juce::Justification::centredLeft, false);
    }
    {
        const float bx = 330.0f, bw = 84.0f, by = my + 5.0f, c = haveView ? corrSm : 1.0f;
        g.setColour (P.line.withAlpha (0.8f)); g.fillRect (bx, by, bw, 5.0f);
        g.setColour (P.dim); g.fillRect (bx + bw * 0.5f - 0.5f, by - 2.0f, 1.0f, 9.0f);
        g.setColour ((c < 0.0f ? kRust : P.accent).withAlpha (0.95f)); g.fillEllipse (bx + bw * (0.5f + 0.5f * c) - 3.0f, by - 1.0f, 7.0f, 7.0f);
        g.setColour (P.ink); g.setFont (cinzel (8.0f));
        g.drawText ((c >= 0.0f ? "+" : "") + juce::String (c, 2), juce::Rectangle<float> (bx + bw + 8.0f, my, 40.0f, 14.0f), juce::Justification::centredLeft, false);
    }
}

//==============================================================================
RiftEditor::RiftEditor (RiftProcessor& p)
    : Editor (p, { "Rift", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);
    button ("FLATTEN", [this] { resetAll(); })->setTooltip ("Every band back to 100 %, Span 100, Conjure and Anchor 0.");
    button ("MONO CHECK", [this] { typed.setParamFromUi (pMono, typed.getParam (pMono) > 0.5f ? 0.0f : 1.0f); })->setTooltip ("Plays the sound as a mono speaker would hear it. Click again to go back.");

    setting (pSpan, "Span");
    setting (pConjure, "Conjure");
    setting (pAnchor, "Anchor");
    setting (pWard, "Ward");
    setting (pWardDb, "Ward limit");
    setting (pMatch, "Match level");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
}

void RiftEditor::resetAll()
{
    for (int i = 0; i <= pAnchor; ++i)
        if (auto* prm = typed.state->getParameter (typed.info (i).id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->getDefaultValue());
            prm->endChangeGesture();
        }
}

void RiftEditor::tick() {}

void RiftEditor::status (juce::String& s)
{
    if (stage.hoverText.isNotEmpty()) { s = stage.hoverText; return; }
    if (! stage.haveView) { s = "Drag a bar for a band's width"; return; }
    const auto& v = stage.view;
    s = "Fold-down " + juce::String (v.foldLossDb, 1) + " dB   .   Correlation " + juce::String (v.corr, 2)
        + (v.wardGain < 0.97f ? "   .   Ward holding back" : juce::String());
}
