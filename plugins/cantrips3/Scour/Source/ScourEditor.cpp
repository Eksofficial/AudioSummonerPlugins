#include "ScourEditor.h"
#include "SkRiteSound.h"
#include <cmath>

using namespace scr;
using sk::rite2::Icon;
using sk::rite2::pal;
using sk::rite2::mono;
using sk::rite2::cinzel;

namespace
{
    // each module's colour (the chain, the spectrum, its controls)
    const juce::Colour kModCol[kModules] = { juce::Colour (0xff7fd3c4), juce::Colour (0xffb59cff), juce::Colour (0xffff8a7a), juce::Colour (0xffffd37a), juce::Colour (0xff9fe07a), juce::Colour (0xfff2a65a), juce::Colour (0xffe58fd0), juce::Colour (0xff8fc2ff), juce::Colour (0xffe0d86a) };
    const Icon kModIcon[kModules] = { Icon::noise, Icon::tail, Icon::click, Icon::ess, Icon::hum, Icon::wave, Icon::lowcut, Icon::mix, Icon::swap };
    const char* const kModShort[kModules] = { "Noise", "Room", "Click", "Ess", "Hum", "Clip", "Pop", "Wind", "Bleed" };
    float bandHz (int b) { return 30.0f * std::pow (20000.0f / 30.0f, ((float) b + 0.5f) / (float) Dsp::kBands); }

    void scourMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)   // the mark: a brush stroke over a line
    {
        g.setColour (c);
        juce::Path p;
        p.startNewSubPath (r.getX(), r.getBottom() - 3.0f);
        p.quadraticTo (r.getCentreX(), r.getY(), r.getRight(), r.getY() + 3.0f);
        g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine (r.getX(), r.getBottom(), r.getRight(), r.getBottom(), 1.0f);
    }

    const char* const kAbout =
        "Scour is restoration you can push past the edge: Denoise, De-reverb, De-click, De-ess, Crackle & Hum, De-clip, De-plosive, Wind and De-bleed.\n\n"
        "Pick a module with the switch (or click its node in the chain). The cells and knobs follow it: On, Delta (hear only what it removes), Bypass, "
        "its own settings, Ghost (lay the removed part back under the sound) and Remove, which goes past 100 % for the extreme.\n\n"
        "The modules run from left to right, as the chain at the top shows: drag one to run it earlier or later. Any order works; one that pulls apart modules which share a stage "
        "adds latency, and the screen says how much while you drag. Ghost Out sends every Ghost to channels 3 and 4 instead of the mix. Learn (on Noise): press it, play "
        "a stretch of noise alone, press it again. Or drop a sound on the window and its spectrum becomes the print.\n\n"
        "Morph (at the foot) slides from the original (0) through the scoured sound (50) to only what was removed (100). Bypass switches the picked module off without losing its settings. Latency is about 67 ms at 48 kHz in the usual order (at most 184 ms).\n\n"
        "De-bleed takes one microphone's leak out of the other (a pair needs it; keep Bleed Limit low if one voice sits in both). Learn Hum (on Crackle & Hum): press it, play the hum alone for a few seconds, press it again, and the notches use its exact pitch. "
        "The chips on the screen show WHAT CHANGED (everything removed, the last 10 seconds) and switch to A, the original at the scoured sound's loudness, so you compare sound and not volume.";
}

namespace { void scourPalette() { sk::rite2::slate (juce::Colour (0xffffa94d), juce::Colour (0xffffe2b8), juce::Colour (0xffffb766)); } }

juce::AudioProcessorEditor* ScourTraits::createEditor (sk::SkProcessorBase& p)
{
    scourPalette();
    return sk::rite2::makeEditor<ScourEditor> (static_cast<ScourProcessor&> (p));
}

//==============================================================================
juce::Point<float> ScourStage::nodeAt (int slot) const
{
    const float x0 = 34.0f, x1 = (float) getWidth() - 34.0f;
    return { x0 + (x1 - x0) * (float) slot / (float) (kModules - 1), 24.0f + (slot % 2 == 0 ? 4.0f : -4.0f) };
}

Chain ScourStage::chainNow() const { return chainOf ((int) std::lround (typed.getParam (pOrder)), (int) std::lround (typed.getParam (pChain))); }

Chain ScourStage::chainShown() const
{
    auto c = chainNow();
    if (dragged < 0) return c;
    Chain out {}; int k = 0;
    for (int m : c) if (m != dragged) { if (k == dropSlot) ++k; out[(size_t) k++] = m; }
    out[(size_t) dropSlot] = dragged;
    return out;
}

int ScourStage::slotUnder (juce::Point<float> p) const
{
    for (int i = 0; i < kModules; ++i) { const auto c = nodeAt (i); if (std::abs (p.x - c.x) < 15.0f && p.y > c.y - 16.0f && p.y < c.y + 30.0f) return i; }
    return -1;
}

void ScourStage::glide()
{
    const auto ch = chainShown();
    for (int i = 0; i < kModules; ++i)
    {
        const int m = ch[(size_t) i];
        const auto to = m == dragged ? dragAt : nodeAt (i);
        at[m] = ! placed || m == dragged || at[m].getDistanceFrom (to) < 0.3f ? to : at[m] + (to - at[m]) * 0.45f;
    }
    placed = true;
}

// the chain: a node per module in the order they run, lit when on, ringed when picked; the one you drag follows the pointer and the others make room
void ScourStage::chain (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& P = sk::rite::screenOrPal();
    if (! placed) glide();
    const auto ch = chainShown();
    juce::Path line;
    line.startNewSubPath (r.getX() + 6.0f, nodeAt (0).y);
    for (int i = 0; i < kModules; ++i) line.lineTo (ch[(size_t) i] == dragged ? nodeAt (i) : at[ch[(size_t) i]]);
    line.lineTo (r.getRight() - 6.0f, nodeAt (kModules - 1).y);
    g.setColour (P.line.brighter (0.15f));
    g.strokePath (line, juce::PathStrokeType (1.4f));
    g.setFont (mono (7.0f));
    g.setColour (P.dim);
    g.drawText ("IN", juce::Rectangle<float> (r.getX() + 2.0f, nodeAt (0).y + 6.0f, 20.0f, 9.0f), juce::Justification::centredLeft, false);
    g.drawText ("OUT", juce::Rectangle<float> (r.getRight() - 22.0f, nodeAt (kModules - 1).y + 6.0f, 20.0f, 9.0f), juce::Justification::centredRight, false);
    const float R = 12.0f;
    if (dragged >= 0)   // the place it would land
    {
        const auto c = nodeAt (dropSlot);
        juce::Path spot; const float q = R + 2.5f;
       #ifdef SK_GRIMOIRE
        spot = sk::gm::diamondPath (c, q);
       #else
        spot.addEllipse (c.x - q, c.y - q, q * 2.0f, q * 2.0f);
       #endif
        g.setColour (P.bg); g.fillPath (spot);
        juce::Path dashed; const float dash[2] = { 3.0f, 3.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, spot, dash, 2);
        g.setColour (kModCol[dragged]); g.fillPath (dashed);
    }
    for (int k = 0; k <= kModules; ++k)
    {
        const int m = k < kModules ? ch[(size_t) k] : dragged;   // (the dragged one last, over the others)
        if (m < 0 || (k < kModules && m == dragged)) continue;
        const auto c = at[m];
        const bool byp = typed.getParam (modBypass (m)) > 0.5f, on = typed.getParam (modOn (m)) > 0.5f && ! byp, kept = on && typed.getParam (modKeep (m)) > 0.5f, picked = m == selected;
        const auto col = kModCol[m];
        if (on) sk::rite2::glow (g, c, 22.0f, col, 0.35f);
       #ifdef SK_GRIMOIRE
        {
            const auto shape = sk::gm::diamondPath (c, R + 2.5f);
            g.setColour (on ? col.withAlpha (0.26f).overlaidWith (juce::Colour (sk::gm::screenTheme().panel)) : juce::Colour (sk::gm::screenTheme().card)); g.fillPath (shape);
            g.setColour (on || m == dragged ? col : P.line.brighter (0.25f)); g.strokePath (shape, juce::PathStrokeType (on ? 1.5f : 1.0f));
            if (picked) { g.setColour (P.ink); g.strokePath (sk::gm::diamondPath (c, R + 6.0f), juce::PathStrokeType (1.0f)); }
            sk::gm::diamond (g, c, 4.2f, on ? col : P.dim);
            g.setColour (picked || m == dragged ? P.ink : P.dim); g.setFont (sk::gm::book (9.5f));
            g.drawText (juce::String (byp ? "Bypass" : (kept ? "Delta" : kModShort[m])), juce::Rectangle<float> (c.x - 24.0f, c.y + R + 5.0f, 48.0f, 12.0f), juce::Justification::centred, false);
            continue;
        }
       #endif
        g.setColour (on ? col.withAlpha (0.22f).overlaidWith (P.bg) : P.bg);
        g.fillEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f);
        g.setColour (on ? col : P.line.brighter (0.2f));
        g.drawEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f, on ? 1.6f : 1.1f);
        if (picked) { g.setColour (P.ink.withAlpha (0.9f)); g.drawEllipse (c.x - R - 4.0f, c.y - R - 4.0f, (R + 4.0f) * 2.0f, (R + 4.0f) * 2.0f, 1.0f); }
        sk::rite2::drawIcon (g, kModIcon[m], { c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f }, on ? col : P.dim, 1.3f);
        g.setColour (picked ? P.ink : P.dim);
        g.setFont (mono (7.0f));
        g.drawText (juce::String (byp ? "BYPASS" : (kept ? "DELTA" : kModShort[m])).toUpperCase(), juce::Rectangle<float> (c.x - 24.0f, c.y + R + 6.0f, 48.0f, 9.0f), juce::Justification::centred, false);
    }
}

juce::Rectangle<float> ScourStage::chipRect (int i, juce::Rectangle<float> sp) const
{
    const float w = 62.0f, gap = 4.0f;
    return { sp.getRight() - (float) (2 - i) * w - (float) (1 - i) * gap, sp.getY(), w, 11.0f };
}

// what changed: the difference between the original and the scoured sound, band by band over the last ten seconds (newest on the right)
void ScourStage::changed (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& P = sk::rite::screenOrPal();
    const auto a = r.withTrimmedBottom (12.0f).withTrimmedTop (13.0f);
    juce::Image im (juce::Image::ARGB, kChgCols, kChgBands, true);
    for (int c = 0; c < kChgCols; ++c)
    {
        const int col = (view.chgPos + c) % kChgCols;
        for (int b = 0; b < kChgBands; ++b)
        {
            const float v = (float) view.chg[col][b] / 255.0f;
            im.setPixelAt (c, kChgBands - 1 - b, P.bg.interpolatedWith (P.accent, std::sqrt (v)));
        }
    }
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    g.drawImage (im, a);
    g.setColour (P.line); g.drawRect (a, 1.0f);
    g.setFont (mono (7.5f)); g.setColour (P.dim);
    g.drawText ("30 HZ", juce::Rectangle<float> (a.getX(), a.getBottom() + 2.0f, 40.0f, 9.0f), juce::Justification::centredLeft, false);
    g.drawText ("20 KHZ", juce::Rectangle<float> (a.getX() + 44.0f, a.getBottom() + 2.0f, 40.0f, 9.0f), juce::Justification::centredLeft, false);
    g.drawText ("-10 S  >  NOW", juce::Rectangle<float> (a.getRight() - 90.0f, a.getBottom() + 2.0f, 90.0f, 9.0f), juce::Justification::centredRight, false);
}

void ScourStage::mouseDown (const juce::MouseEvent& e)
{
    {
        const auto sp = getLocalBounds().toFloat().withTrimmedTop ((float) kChainH + 6.0f).reduced (10.0f, 6.0f);
        if (chipRect (0, sp).contains (e.position)) { viewMode = 1 - viewMode; repaint(); return; }
        if (chipRect (1, sp).contains (e.position)) { typed.setParamFromUi (pAB, haveView && view.abOn ? 0.0f : 1.0f); return; }
    }
    const int s = slotUnder (e.position);
    pressed = s >= 0 && e.mods.isLeftButtonDown() ? chainNow()[(size_t) s] : -1;
}

// a node pressed and let go is picked; pulled more than a few pixels it is dragged, and lands in the place nearest the pointer
void ScourStage::mouseDrag (const juce::MouseEvent& e)
{
    if (pressed < 0) return;
    if (dragged < 0 && e.getDistanceFromDragStart() < 5) return;
    dragged = pressed;
    const float x0 = nodeAt (0).x, x1 = nodeAt (kModules - 1).x;
    dragAt = { juce::jlimit (x0, x1, e.position.x), juce::jlimit (18.0f, 34.0f, e.position.y) };
    dropSlot = juce::jlimit (0, kModules - 1, juce::roundToInt ((dragAt.x - x0) / (x1 - x0) * (float) (kModules - 1)));
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    at[dragged] = dragAt;
    repaint();
}

void ScourStage::mouseUp (const juce::MouseEvent& e)
{
    const int m = pressed; const bool wasDrag = dragged >= 0;
    const auto to = chainShown(); const bool moved = wasDrag && to != chainNow();
    pressed = dragged = -1;
    if (moved) { if (onOrder) onOrder (to); }
    else if (! wasDrag && m >= 0 && onPick) onPick (m);
    mouseMove (e);
    repaint();
}

void ScourStage::mouseMove (const juce::MouseEvent& e)
{
    overChain = slotUnder (e.position) >= 0;
    setMouseCursor (overChain ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}
void ScourStage::mouseExit (const juce::MouseEvent&) { overChain = false; }

// the spectrum: in (dim), out (bright), the removed parts filled in each module's colour, the print dashed, the hum's harmonics as ticks
void ScourStage::spectrum (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& P = sk::rite::screenOrPal();
    const auto a = r.withTrimmedBottom (12.0f);
    const float lo = std::log (30.0f), hi = std::log (20000.0f);
    auto fx = [&] (float f) { return a.getX() + a.getWidth() * (std::log (juce::jlimit (30.0f, 20000.0f, f)) - lo) / (hi - lo); };
    auto dy = [&] (float d) { return a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, (d + 100.0f) / 100.0f); };
    g.setFont (mono (7.5f));
    for (float f : { 100.0f, 1000.0f, 10000.0f })
    {
        g.setColour (P.line.withAlpha (0.5f)); g.drawVerticalLine ((int) fx (f), a.getY(), a.getBottom());
        g.setColour (P.dim); g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "K" : juce::String ((int) f), juce::Rectangle<float> (fx (f) - 18.0f, a.getBottom() + 2.0f, 36.0f, 9.0f), juce::Justification::centred, false);
    }
    for (int d : { -20, -40, -60, -80 }) { g.setColour (P.line.withAlpha (0.35f)); g.drawHorizontalLine ((int) dy ((float) d), a.getX(), a.getRight()); }
    if (! haveView) return;
    auto path = [&] (const float* v)
    {
        juce::Path p;
        for (int b = 0; b < Dsp::kBands; ++b) { const float x = fx (bandHz (b)), y = dy (v[b]); if (b == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); }
        return p;
    };
    auto fill = [&] (const float* v, juce::Colour c, bool picked)
    {
        juce::Path p = path (v);
        p.lineTo (fx (bandHz (Dsp::kBands - 1)), a.getBottom()); p.lineTo (fx (bandHz (0)), a.getBottom()); p.closeSubPath();
        g.setColour (c.withAlpha (picked ? 0.34f : 0.18f)); g.fillPath (p);
        g.setColour (c.withAlpha (picked ? 0.95f : 0.6f)); g.strokePath (path (v), juce::PathStrokeType (picked ? 1.4f : 1.0f));
    };
    const int specMods[3] = { mNoise, mReverb, mEss };
    for (int i = 0; i < 3; ++i) if (typed.getParam (modOn (specMods[i])) > 0.5f) fill (view.remDb[i], kModCol[specMods[i]], specMods[i] == selected);
    if (typed.getParam (pNzOn) > 0.5f)
    {
        juce::Path pr = path (view.printDb), dashed;
        const float dash[2] = { 4.0f, 4.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, pr, dash, 2);
        g.setColour (kModCol[mNoise].withAlpha (0.8f)); g.fillPath (dashed);
    }
    g.setColour (P.dim.withAlpha (0.8f)); g.strokePath (path (view.inDb), juce::PathStrokeType (1.0f));
    g.setColour (P.ink); g.strokePath (path (view.outDb), juce::PathStrokeType (1.7f));
    if (typed.getParam (pHmOn) > 0.5f)
    {
        g.setColour (kModCol[mHum].withAlpha (0.8f));
        for (int h = 1; h <= view.harmonics; ++h) { const float x = fx (view.humHz * (float) h); if (x <= a.getRight()) g.drawLine (x, a.getY() + 2.0f, x, a.getY() + 12.0f, 1.4f); }
    }
}

void ScourStage::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::screenOrPal();
    const auto r = getLocalBounds().toFloat();
    sk::rite2::drawWell (g, r);
    chain (g, r.withHeight ((float) kChainH).reduced (8.0f, 0.0f));
    g.setColour (P.line.withAlpha (0.5f));
    g.fillRect (10.0f, (float) kChainH, r.getWidth() - 20.0f, 1.0f);
    const auto sp = r.withTrimmedTop ((float) kChainH + 6.0f).reduced (10.0f, 6.0f);
    if (viewMode == 1 && haveView) changed (g, sp); else spectrum (g, sp);
    g.setFont (mono (7.5f));
    for (int i = 0; i < 2; ++i)   // the chips: the view and A/B
    {
        const auto c = chipRect (i, sp);
        const bool ab = i == 1, lit = ab ? (haveView && view.abOn) : viewMode == 1;
        g.setColour (lit ? P.accent.withAlpha (0.28f) : P.line.withAlpha (0.25f)); g.fillRoundedRectangle (c, 3.0f);
        g.setColour (lit ? P.accent : P.dim); g.drawRoundedRectangle (c, 3.0f, 0.8f);
        g.drawText (ab ? (lit ? "A ORIGINAL" : "B SCOURED") : (lit ? "CHANGED" : "SPECTRUM"), c, juce::Justification::centred, false);
    }
    if (dragged >= 0)
    {
        const double sr = haveView ? view.sr : 48000.0;
        const int now = juce::roundToInt (1000.0 * latencyOf (chainNow(), sr) / sr), then = juce::roundToInt (1000.0 * latencyOf (chainShown(), sr) / sr);
        g.setColour (P.accent); g.drawText (then == now ? "LATENCY STAYS AT " + juce::String (now) + " MS" : "LATENCY " + juce::String (now) + " TO " + juce::String (then) + " MS", sp.withHeight (11.0f), juce::Justification::centredLeft, false);
    }
    else if (msgTicks > 0) { g.setColour (P.accent); g.drawText (msg, sp.withHeight (11.0f), juce::Justification::centredLeft, false); }
    else if (haveView && view.flushing) { g.setColour (P.accent); g.drawText ("CHANGING THE ORDER", sp.withHeight (11.0f), juce::Justification::centredLeft, false); }
    else if (haveView && view.abOn) { g.setColour (P.accent); g.drawText ("ORIGINAL, LEVEL-MATCHED " + juce::String (view.abGainDb, 1) + " DB", sp.withHeight (11.0f), juce::Justification::centredLeft, false); }
    else if (overChain) { g.setColour (P.dim); g.drawText ("DRAG TO CHANGE THE ORDER", sp.withHeight (11.0f), juce::Justification::centredLeft, false); }
    else if (viewMode == 1) { g.setColour (P.dim); g.drawText ("WHAT CHANGED: EVERYTHING REMOVED, 10 S", sp.withHeight (11.0f), juce::Justification::centredLeft, false); }
    else if (! haveView || view.inLevel < 1.0e-5f) { g.setColour (P.dim); g.drawText ("DROP A SOUND: ITS PRINT", sp.withHeight (11.0f), juce::Justification::centredLeft, false); }
}

//==============================================================================
ScourEditor::ScourEditor (ScourProcessor& p)
    : Editor (p, { "Scour", kAbout, scourMark, "cleans noise, rooms, clicks and hum" }), typed (p), stage (p)
{
    setStage (stage);
    stage.onPick = [this] (int m) { pick (m); };
    stage.onOrder = [this] (const Chain& c) { setChain (c); };

    // the left cells: the picked module's On, Delta and Bypass
    onCell = &cell (false, 0, modOn (mNoise), "On", Icon::power);
    keepCell = &cell (false, 1, modKeep (mNoise), "Delta", Icon::keep);
    keepCell->subFn = [this] { return typed.getParam (modKeep (sel)) > 0.5f ? juce::String ("only the removed") : juce::String(); };
    bypCell = &cell (false, 2, modBypass (mNoise), "Bypass", Icon::swap);
    bypCell->subFn = [this] { return typed.getParam (modBypass (sel)) > 0.5f ? juce::String ("settings kept") : juce::String(); };

    // the right cells: two of the picked module's settings (set in pick), then Ghost Out
    setA = &cell (true, 0, pNzSource, "Print", Icon::print);
    setB = &cell (true, 1, pNzFreeze, "Freeze", Icon::freeze);
    auto& go = cell (true, 2, pGhostOut, "Ghost Out", Icon::output);
    go.valueFn = [this] { return typed.getParam (pGhostOut) > 0.5f ? juce::String ("Ch 3-4") : juce::String ("Mix"); };
    go.subFn = [this] { return typed.getParam (pGhostOut) > 0.5f && stage.haveView && ! stage.view.ghostPairOk ? juce::String ("no pair: in the mix") : juce::String(); };

    // the dials (Ghost, Remove, one more of the module's own) are put in by pick()
    for (auto& kg : knobGrey) kg = [this] { return typed.getParam (modOn (sel)) < 0.5f; };

    // the switch: the modules; the pill: Learn, only where there is something to learn (pick() shows and names it)
    std::vector<sk::rite2::Segments::Seg> segs;
   #ifdef SK_GRIMOIRE
    for (int m = 0; m < kModules; ++m) segs.push_back ({ kModShort[m], kModIcon[m], kModCol[m] });
   #else
    for (int m = 0; m < kModules; ++m) segs.push_back ({ {}, kModIcon[m], kModCol[m] });   // (icons only: nine names do not fit; the chain and the On cell name the module)
   #endif
    auto& sw = segments (segs);
    sw.get = [this] { return sel; };
    sw.set = [this] (int m) { pick (m); };
    sw.setTooltip ("Pick a module: Denoise, De-reverb, De-click, De-ess, Crackle & Hum, De-clip, De-plosive, Wind, De-bleed. The cells and knobs follow it.");
    learnPill = &actionPill ("Learn", [this] { return typed.getParam (sel == mHum ? pHmLearn : pNzLearn) > 0.5f; }, [this]
    {
        const int p = sel == mHum ? pHmLearn : pNzLearn;
        const bool now = typed.getParam (p) > 0.5f;
        if (! now && sel == mNoise) { typed.setParamFromUi (pNzSource, 1.0f); typed.setParamFromUi (pNzOn, 1.0f); }
        typed.setParamFromUi (p, now ? 0.0f : 1.0f);
    });

    // the foot: Morph and Output
    footRow (0, pMorph, "Morph").valueFn = [] (double v)
    {
        const int i = juce::roundToInt (v);
        return juce::String (i) + (i == 0 ? " original" : (i == 50 ? " scoured" : (i == 100 ? " removed" : " %")));
    };
    footRow (1, pOutput, "Output");

    // the gear: the settings the main page doesn't show
    firstPageTitle ("Settings");
    setting (pNzSmooth, "Denoise smooth");
    setting (pNzPrintTrim, "Denoise print level");
    setting (pRvFloor, "De-reverb floor");
    setting (pRvSmooth, "De-reverb smooth");
    setting (pHmFine, "Hum fine tune");
    setting (pHmWidth, "Hum notch width");
    settingButton ("Clear prints", [this]
    {
        typed.putExtra (withoutPrints (typed.extraNow(), true));
        typed.setParamFromUi (pNzSource, 0.0f);
        flash ("PRINTS CLEARED", 90);
    })->setTooltip ("Forget the learned and the dropped prints (Denoise goes back to Adaptive).");
    settingButton ("Reset order", [this] { setChain (chainOf (0, 0)); })->setTooltip ("Put the modules back in the usual order.");
    enableLightMode (scourPalette);

    pick (mNoise);
}

// a new order: one of the ready-made ones when it is one, so a project keeps the plain setting; else your own
void ScourEditor::setChain (const Chain& c)
{
    const int o = orderOf (c);
    if (o == kOwnOrder && chainToIndex (c) != (int) std::lround (typed.getParam (pChain))) typed.setParamFromUi (pChain, (float) chainToIndex (c));
    if (o != (int) std::lround (typed.getParam (pOrder))) typed.setParamFromUi (pOrder, (float) o);
    stage.repaint();
}

// the controls follow the picked module
void ScourEditor::pick (int m)
{
    sel = juce::jlimit (0, kModules - 1, m);
    stage.selected = sel;
    const auto col = kModCol[sel];
    for (auto* c : { onCell, keepCell, bypCell }) c->tint = col;
    onCell->bind (modOn (sel));
    onCell->subFn = [this] { return juce::String (kModuleNames[sel]); };
    keepCell->bind (modKeep (sel));
    bypCell->bind (modBypass (sel));
    learnPill->setVisible (sel == mNoise || sel == mHum);
    learnPill->setButtonText (sel == mHum ? "Learn Hum" : "Learn");
    learnPill->setTooltip (sel == mHum ? "Learn the hum: press, play a stretch with only the hum (two seconds or more), press again. The notches then use its exact pitch (Mains: Learned)."
                                       : "Learn the noise: press, play a stretch of noise alone, press again. Denoise then uses that print (Noise Print: Learned).");
    knob (0, modGhost (sel), "Ghost").valueFn = [] (double v) { return v <= kGhostOff + 0.05 ? juce::String ("OFF") : juce::String (v, 1) + " dB"; };
    knob (1, modRemove (sel), "Remove");
    auto off = [this] { return typed.getParam (modOn (sel)) < 0.5f; };
    setA->greyFn = setB->greyFn = off;
    keepCell->greyFn = bypCell->greyFn = off;
    setA->tint = setB->tint = col;

    // a cell back to plain: its value from the setting, no menu of its own, no light of its own
    auto plain = [] (sk::rite2::Cell& c, int param, const juce::String& name, Icon ic)
    {
        c.valueFn = nullptr; c.subFn = nullptr; c.litFn = nullptr; c.menuFn = nullptr; c.pickFn = nullptr; c.onClick = nullptr; c.tip = {};
        c.name = name; c.icon = ic;
        c.bind (param);
        if (param < 0) c.setTooltip ({});
    };
    switch (sel)
    {
        case mNoise:
            plain (*setA, pNzSource, "Noise Print", Icon::print);
            setA->subFn = [this]
            {
                if (! stage.haveView) return juce::String();
                if (stage.view.learning) return juce::String (stage.view.learnSec, 1) + " s heard";
                return juce::String (typed.getParam (pNzSource) > 0.5f && ! (stage.view.learnedValid || stage.view.droppedValid) ? "none yet" : "");
            };
            plain (*setB, pNzFreeze, "Freeze", Icon::freeze);
            knob (2, pNzFloor, "Floor");
            break;
        case mReverb:
            plain (*setA, pRvDecay, "Decay", Icon::clock);
            setA->greyFn = [this] { return typed.getParam (pRvOn) < 0.5f || typed.getParam (pRvAuto) > 0.5f; };
            setA->subFn = [this] { return typed.getParam (pRvAuto) > 0.5f ? juce::String ("auto sets it") : juce::String(); };
            plain (*setB, pRvAuto, "Auto Decay", Icon::autoGain);
            setB->subFn = [this] { return stage.haveView && typed.getParam (pRvAuto) > 0.5f ? "RT " + juce::String (stage.view.rt[3], 2) + " s" : juce::String(); };
            knob (2, pRvTail, "Tail Starts");
            break;
        case mClick:
            plain (*setA, -1, "Found", Icon::click);
            setA->valueFn = [this] { return stage.haveView ? juce::String (juce::roundToInt (stage.view.clicksPerSec)) + " / s" : juce::String ("--"); };
            setA->subFn = [] { return juce::String ("clicks repaired"); };
            setA->setTooltip ("How many clicks De-click is repairing each second now.");
            plain (*setB, -1, "Look-ahead", Icon::clock);
            setB->valueFn = [this] { return stage.haveView ? juce::String (juce::roundToInt (stage.view.latencyMs)) + " ms" : juce::String ("--"); };
            setB->subFn = [] { return juce::String ("whole latency"); };
            setB->setTooltip ("Scour's latency: the time stage looks ahead to repair a click before it plays.");
            knob (2, pClWidth, "Click Width");
            break;
        case mEss:
            plain (*setA, pEsFreq, "Ess Band", Icon::ess);
            plain (*setB, pEsSens, "Sensitivity", Icon::wave);
            setB->subFn = [this] { return stage.haveView && typed.getParam (pEsOn) > 0.5f ? "-" + juce::String (stage.view.esRedDb, 1) + " dB now" : juce::String(); };
            knob (2, pEsRange, "Range");
            break;
        case mClip:
            plain (*setA, pCpLevel, "Clip Level", Icon::wave);
            setA->valueFn = [this] { const float v = typed.getParam (pCpLevel); return v <= -23.95f ? juce::String ("AUTO") : juce::String (v, 1) + " dB"; };
            plain (*setB, -1, "Repaired", Icon::click);
            setB->valueFn = [this] { return stage.haveView ? juce::String (juce::roundToInt (stage.view.clipsPerSec)) + " / s" : juce::String ("--"); };
            setB->subFn = [] { return juce::String ("flat tops redrawn"); };
            setB->setTooltip ("How many clipped runs De-clip is redrawing each second now.");
            knob (2, pCpRun, "Longest");
            break;
        case mPlosive:
            plain (*setA, pPlFreq, "Band", Icon::lowcut);
            plain (*setB, -1, "Pop", Icon::wave);
            setB->valueFn = [this] { return stage.haveView && typed.getParam (pPlOn) > 0.5f ? "-" + juce::String (stage.view.plRedDb, 1) + " dB" : juce::String ("--"); };
            setB->subFn = [] { return juce::String ("turned down now"); };
            setB->setTooltip ("How far De-plosive is turning the low band down at this moment.");
            knob (2, pPlSens, "Sensitivity");
            break;
        case mBleed:
            plain (*setA, pBlMax, "Bleed Limit", Icon::gain);
            plain (*setB, pBlSpeed, "Speed", Icon::clock);
            knob (2, pBlLen, "Length");
            break;
        case mWind:
            plain (*setA, pWnFreq, "Band", Icon::lowcut);
            plain (*setB, -1, "Wind", Icon::wave);
            setB->valueFn = [this] { return stage.haveView && typed.getParam (pWnOn) > 0.5f ? "-" + juce::String (stage.view.wnRedDb, 1) + " dB" : juce::String ("--"); };
            setB->subFn = [] { return juce::String ("turned down now"); };
            setB->setTooltip ("How far Wind is turning the low band down at this moment.");
            knob (2, pWnSens, "Sensitivity");
            break;
        default:
            plain (*setA, pHmMains, "Mains", Icon::hum);
            setA->menuFn = [this] (juce::PopupMenu& m)
            {
                const int cur = (int) std::lround (typed.getParam (pHmMains));
                for (int i = 0; i < 4; ++i) m.addItem (i + 1, kMainsNames[i], i != 3 || (stage.haveView && stage.view.humLearned), i == cur);
                m.addSeparator();
                m.addItem (10, typed.getParam (pHmLearn) > 0.5f ? "Stop learning the hum" : "Learn Hum: play the hum alone, then stop");
            };
            setA->pickFn = [this] (int r)
            {
                if (r == 10) { typed.setParamFromUi (pHmLearn, typed.getParam (pHmLearn) > 0.5f ? 0.0f : 1.0f); return; }
                typed.setParamFromUi (pHmMains, (float) (r - 1));
            };
            setA->subFn = [this] { return stage.haveView && typed.getParam (pHmOn) > 0.5f ? juce::String (stage.view.humHz, 1) + " Hz x" + juce::String (stage.view.harmonics) : juce::String(); };
            plain (*setB, pHmCrackle, "Crackle", Icon::noise);
            setB->subFn = [this] { return stage.haveView && typed.getParam (pHmOn) > 0.5f && typed.getParam (pHmCrackle) > 0.5f ? juce::String (juce::roundToInt (stage.view.cracklesPerSec)) + " / s" : juce::String(); };
            knob (2, pHmHarm, "Harmonics");
            break;
    }
    if (setA->greyFn == nullptr) setA->greyFn = off;
    repaintControls();
    stage.repaint();
}

//==============================================================================
bool ScourEditor::isInterestedInFileDrag (const juce::StringArray& files) { return sk::rite::wantsAudio (files); }

// a dropped sound: its mean spectrum (up to 60 s of it, mixed to mono) becomes Denoise's print
void ScourEditor::filesDropped (const juce::StringArray& files, int, int)
{
    flash ("READING THE SOUND...", 240);
    juce::Component::SafePointer<ScourEditor> safe (this);
    const juce::StringArray list (files);
    juce::Thread::launch ([safe, list]   // the decode and the spectrum run off the window's thread (up to 60 s of sound)
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        for (auto& f : list)
        {
            std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (juce::File (f)));
            if (rd == nullptr) continue;
            const int n = (int) juce::jmin<juce::int64> (rd->lengthInSamples, (juce::int64) (rd->sampleRate * 60.0));
            if (n < 256) continue;
            juce::AudioBuffer<float> buf ((int) rd->numChannels, n);
            rd->read (&buf, 0, n, 0, true, true);
            std::vector<float> mono ((size_t) n, 0.0f);
            for (int c = 0; c < buf.getNumChannels(); ++c) { const float* s = buf.getReadPointer (c); for (int i = 0; i < n; ++i) mono[(size_t) i] += s[i] / (float) buf.getNumChannels(); }
            auto print = printFromSound (mono.data(), n, rd->sampleRate);
            const double sr = rd->sampleRate; const auto name = juce::File (f).getFileNameWithoutExtension().toUpperCase();
            juce::MessageManager::callAsync ([safe, print = std::move (print), sr, name]() mutable
            {
                if (safe == nullptr) return;
                safe->typed.putExtra (withDropPrint (safe->typed.extraNow(), print, sr));   // (kept even while the host runs no audio)
                safe->flash ("PRINT: " + name, 120);
                safe->typed.setParamFromUi (pNzSource, 2.0f);
                safe->typed.setParamFromUi (pNzOn, 1.0f);
                safe->pick (mNoise);
            });
            return;
        }
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->flash ("THAT FILE COULD NOT BE READ", 90); });
    });
}

void ScourEditor::tick()
{
    if (typed.copyView (stage.view)) stage.haveView = true;
    if (stage.msgTicks > 0) --stage.msgTicks;
    stage.glide();
    if (stage.haveView)
    {
        const auto& v = stage.view;
        if (lastHumSerial < 0) lastHumSerial = v.humSerial;
        if (v.humLearning) flash ("LEARNING THE HUM " + juce::String (v.humLearnSec, 1) + " S", 4);
        else if (v.humSerial != lastHumSerial)
        {
            lastHumSerial = v.humSerial;
            if (v.humLearnOk)
            {
                typed.setParamFromUi (pHmMains, 3.0f); typed.setParamFromUi (pHmOn, 1.0f);
                flash ("HUM LEARNED: " + juce::String (v.humF0, 2) + " HZ X" + juce::String (v.humHarmonics), 180);
                pick (mHum);
            }
            else flash ("NO HUM FOUND (NEEDS 1.5 S OF IT)", 150);
        }
    }
    stage.repaint();
}

void ScourEditor::status (juce::String& s)
{
    juce::String on;
    int n = 0;
    for (int m = 0; m < kModules; ++m) if (typed.getParam (modOn (m)) > 0.5f) { on << (n++ > 0 ? ", " : "") << kModShort[m]; }
    s = n == 0 ? juce::String ("Every module is off") : "On: " + on;
    for (int m = 0; m < kModules; ++m) if (typed.getParam (modOn (m)) > 0.5f && typed.getParam (modKeep (m)) > 0.5f) { s << "   .   Delta is on: you hear only what is removed"; break; }
    if (stage.haveView && stage.view.learning) s << "   .   Learning the noise";
}

void ScourEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    right = sk::gm::layout (proc.getTotalNumOutputChannels()) + (stage.haveView ? "   .   " + juce::String (juce::roundToInt (stage.view.latencyMs)) + " ms latency" : juce::String());
}
