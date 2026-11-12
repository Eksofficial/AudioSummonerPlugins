#include "ConfluxEditor.h"
#include "ConfluxDivine.h"
#include <algorithm>
#include <cmath>

using namespace cfx;
using namespace cfx::ui;
using fx::kPi;
using fx::kTwoPi;

juce::AudioProcessorEditor* ConfluxTraits::createEditor (sk::SkProcessorBase& p)
{
    cfx::look::applyPalette();
    return new cfx::ui::ConfluxWindow (static_cast<ConfluxProcessor&> (p));
}

namespace
{
    // one line about each Invocation, for the drawer
    const char* const kLore[kNumInv] = {
        "It swallows the dry sound and holds the tail. The tail can bloom back toward the source.",
        "Every repeat is a ghost that ages: it drifts in pitch, dulls and withers. Ghosts spawn on hits.",
        "The curve is damaged by the sound that passes through it. Rot builds until you Purify.",
        "A choir with personalities, restless and spread wide. Harmonise makes the voices follow a key.",
        "A comb with mass, dragged by an outside force, so it bends instead of sweeping.",
        "The sweep also moves the sound between planes: middle, sides, left and right.",
        "Conceals whatever is loudest in the Ritual by carving out those bands.",
        "Grains from the input or from the Echo's ghosts, reversed, frozen or scrambled.",
        "Restrains the whole Ritual, or the effect of one chosen Invocation.",
        "Tape varispeed: stop, wind back up, run in reverse, with wow and flutter on top.",
        "Repeats the last slice in rhythm. The pitch steps with each repeat; a pattern sets which sound.",
        "Seven zones and six ways to tear the buffer: reverse, skip, tear, shift bits, drop the pitch, freeze.",
        "Stretches a rolling buffer without changing its pitch, or holds it still.",
        "A ring modulator whose carrier is a bell: harmonic or inharmonic partials, tuned by note.",
        "A tail that rises: each pass climbs and fades into light. The Void's opposite.",
        "Circles the sound around you, free or locked to the host's tempo.",
        "Chops the level in sine, square, saw or random, synced, with a stereo offset and a pattern.",
        "Tuned bodies (Bell, Chamber, Strings) that ring when the sound strikes them.",
        "Tightens hits and shapes tails, with hold, release and a short look-ahead.",
    };

    juce::String placeTag (int k) { return k < kSlots ? "#" + juce::String (k + 1) : "L" + juce::String (k - kSlots + 1); }
    juce::String placeLong (int k) { return k < kSlots ? "place " + juce::String (k + 1) : "lane " + juce::String (k - kSlots + 1); }

    juce::String shortLabel (int p)
    {
        juce::String s = juce::String (kParams[p].name).fromFirstOccurrenceOf (" ", false, false);
        if (s.startsWith ("Use ")) s = s.substring (4);
        if (s == "Wind-up Time") s = "Wind-up";
        if (s == "Stop Switch") s = "Stop Switch";
        return s;
    }

    juce::Font body (float h) { return juce::Font (juce::FontOptions (h)); }

    void section (juce::Graphics& g, const juce::String& text, float y, float w)
    {
        g.setColour (look::kLine);
        g.fillRect (12.0f, y, w - 24.0f, 1.0f);
        g.setColour (look::kDim);
        g.setFont (sk::rite::cinzel (9.5f).withExtraKerningFactor (0.22f));
        g.drawText (text, juce::Rectangle<float> (12.0f, y + 3.0f, w - 24.0f, 12.0f), juce::Justification::centredLeft, false);
    }
}

//==============================================================================
void Layout::read (const ConfluxProcessor& p)
{
    for (auto& a : at) a = -1;
    nRing = nLane = 0;
    for (int k = 0; k < kPlaces; ++k)
    {
        const int v = (int) std::lround (p.getParam (placeParam (k)));
        raw[k] = (v >= 1 && v <= kNumInv) ? v : 0;
        inv[k] = -1;
        if (raw[k] == 0) continue;
        const int i = raw[k] - 1;
        if (at[i] >= 0) continue;          // a later duplicate: empty, as the engine treats it
        at[i] = k;
        inv[k] = i;
        if (k < kSlots) ++nRing; else ++nLane;
    }
}

bool Layout::sameAs (const Layout& o) const
{
    for (int k = 0; k < kPlaces; ++k)
        if (raw[k] != o.raw[k]) return false;
    return true;
}

//==============================================================================
Pick::Pick (ConfluxProcessor& p, int param, juce::String label)
    : info (p.info (param)), name (std::move (label))
{
    setTooltip (p.paramHelp (param));
    if (auto* rp = p.state->getParameter (info.id))
    {
        att = std::make_unique<juce::ParameterAttachment> (*rp, [this] (float v) { value = v; repaint(); });
        att->sendInitialUpdate();
    }
}

void Pick::set (float v)
{
    if (att != nullptr) att->setValueAsCompleteGesture (juce::jlimit (info.lo, info.hi, v));
}

void Pick::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    const auto b = getLocalBounds().toFloat();
    const bool hot = isMouseOver (true);
    const juce::Point<float> c (b.getCentreX(), 33.0f);
    sk::rite::glow (g, c, 34.0f, P.glow, 0.05f + 0.3f * lit + (hot ? 0.08f : 0.0f));

    if (info.kind == 1)
    {
        const bool on = value > 0.5f;
        const juce::Rectangle<float> tr (c.x - 19.0f, c.y - 9.0f, 38.0f, 18.0f);
        g.setColour (P.bg.withAlpha (0.92f));
        g.fillRoundedRectangle (tr, 9.0f);
        g.setColour (on ? P.accent : (hot ? P.dim : P.line));
        g.drawRoundedRectangle (tr, 9.0f, 1.3f);
        const float kx = on ? tr.getRight() - 9.0f : tr.getX() + 9.0f;
        if (on) sk::rite::glow (g, { kx, c.y }, 13.0f, P.glow, 0.6f);
        g.setColour (on ? P.accent2 : P.dim);
        g.fillEllipse (kx - 5.5f, c.y - 5.5f, 11.0f, 11.0f);
        g.setFont (sk::rite::mono (9.5f));
        g.drawText (on ? "ON" : "OFF", juce::Rectangle<float> (0.0f, c.y + 12.0f, b.getWidth(), 12.0f), juce::Justification::centred, false);
    }
    else
    {
        const juce::Rectangle<float> box (5.0f, c.y - 15.0f, b.getWidth() - 10.0f, 30.0f);
        g.setColour (P.bg.withAlpha (0.92f));
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (hot ? P.accent : P.line);
        g.drawRoundedRectangle (box, 4.0f, 1.2f);
        g.setColour (hot ? P.accent : P.dim);
        for (int side = 0; side < 2; ++side)
        {
            const float x = side == 0 ? box.getX() + 7.0f : box.getRight() - 7.0f, d = side == 0 ? 1.0f : -1.0f;
            juce::Path a;
            a.startNewSubPath (x + 2.5f * d, c.y - 4.0f);
            a.lineTo (x - 1.5f * d, c.y);
            a.lineTo (x + 2.5f * d, c.y + 4.0f);
            g.strokePath (a, juce::PathStrokeType (1.3f));
        }
        g.setColour (hot ? P.ink : P.accent2);
        g.setFont (sk::rite::cinzel (10.0f));
        g.drawFittedText (skc::formatValue (info, value).toUpperCase(), box.reduced (13.0f, 2.0f).toNearestInt(), juce::Justification::centred, 2, 0.7f);
        const int n = info.numChoices;
        if (n > 1 && n <= 12)
        {
            const int cur = (int) std::lround (value);
            const float sp = juce::jmin (6.0f, (box.getWidth() - 10.0f) / (float) n), x0 = c.x - sp * (float) (n - 1) * 0.5f;
            for (int i = 0; i < n; ++i)
            {
                const float r = i == cur ? 1.8f : 1.0f;
                g.setColour (i == cur ? P.accent : P.line.brighter (0.3f));
                g.fillEllipse (x0 + sp * (float) i - r, c.y + 20.0f - r, r * 2.0f, r * 2.0f);
            }
        }
    }
    g.setColour (hot ? P.ink : P.dim);
    g.setFont (sk::rite::cinzel (10.0f).withExtraKerningFactor (0.1f));
    g.drawFittedText (name.toUpperCase(), juce::Rectangle<int> (0, 64, getWidth(), 14), juce::Justification::centred, 1, 0.7f);
}

void Pick::mouseDown (const juce::MouseEvent& e)
{
    if (info.kind == 1) { set (value > 0.5f ? 0.0f : 1.0f); return; }
    const int n = juce::jmax (1, info.numChoices), cur = (int) std::lround (value);
    const float x = e.position.x, w = (float) getWidth();
    if (x < w * 0.3f) { set ((float) ((cur - 1 + n) % n)); return; }
    if (x > w * 0.7f) { set ((float) ((cur + 1) % n)); return; }
    juce::PopupMenu m;
    for (int i = 0; i < n && info.choices != nullptr; ++i) m.addItem (i + 1, info.choices[i], true, i == cur);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                     [safe = juce::Component::SafePointer<Pick> (this)] (int r) { if (safe != nullptr && r > 0) safe->set ((float) (r - 1)); });
}

void Pick::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (std::abs (w.deltaY) < 0.01f) return;
    const int n = juce::jmax (2, info.kind == 1 ? 2 : info.numChoices), cur = (int) std::lround (value);
    set ((float) juce::jlimit (0, n - 1, cur + (w.deltaY > 0 ? 1 : -1)));
}

//==============================================================================
// The Codex
Codex::Codex (RitualPanel& p) : panel (p)
{
    const auto& P = sk::rite::pal();
    // (no search box: the Codex only lists the nineteen Invocations)
    search.setTextToShowWhenEmpty ("Search the Codex", P.dim);
    search.setFont (body (13.0f));
    search.setColour (juce::TextEditor::backgroundColourId, P.bg.withAlpha (0.85f));
    search.setColour (juce::TextEditor::textColourId, P.ink);
    search.setColour (juce::TextEditor::outlineColourId, P.line);
    search.setColour (juce::TextEditor::focusedOutlineColourId, P.accent);
    search.setColour (juce::TextEditor::highlightColourId, P.accent.withAlpha (0.3f));
    search.setColour (juce::CaretComponent::caretColourId, P.accent);
    search.setIndents (8, 5);
    search.setTooltip ("Search by name, function (reverb, delay...) or discipline.");
    search.onTextChange = [this] { rebuild(); repaint(); };
    search.onEscapeKey = [this] { search.clear(); rebuild(); repaint(); };
    rebuild();
}

void Codex::rebuild()
{
    entries.clear();
    const auto q = search.getText().trim().toLowerCase();
    auto matches = [&q] (int inv)
    {
        if (q.isEmpty()) return true;
        return (juce::String (kInvNames[inv]) + " " + kInvFns[inv] + " " + kInvDisc[inv]).toLowerCase().contains (q);
    };
    float y = 0.0f;
    for (int d = 0; d < 4; ++d)
    {
        bool any = false;
        for (int inv = 0; inv < kNumInv; ++inv) if (look::disciplineOf (inv) == d && matches (inv)) any = true;
        if (! any) continue;
        entries.push_back ({ 0, d, -1, y, 22.0f });
        y += 22.0f;
        for (int inv = 0; inv < kNumInv; ++inv)
            if (look::disciplineOf (inv) == d && matches (inv)) { entries.push_back ({ 1, d, inv, y, 30.0f }); y += 30.0f; }
        y += 4.0f;
    }
    contentH = y + 6.0f;
    target = juce::jlimit (0.0f, maxScroll(), target);
    hover = -1;
}

void Codex::resized() {}

void Codex::frame (float dt)
{
    t += dt;
    scroll = fx::approach (scroll, target, 16.0f, dt);
    if (((int) (t * 40.0f) & 1) == 0) repaint();
}

int Codex::entryAt (juce::Point<float> p) const
{
    const auto a = listArea();
    if (! a.contains (p)) return -1;
    const float ly = p.y - a.getY() + scroll;
    for (size_t i = 0; i < entries.size(); ++i)
        if (ly >= entries[i].y && ly < entries[i].y + entries[i].h) return (int) i;
    return -1;
}

void Codex::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    const float w = (float) getWidth();
    g.setColour (look::kPanel.withAlpha (0.9f));
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (P.line);
    g.drawRoundedRectangle (b, 5.0f, 1.0f);

    g.setColour (P.dim);
    g.setFont (sk::rite::cinzel (10.5f).withExtraKerningFactor (0.22f));
    g.drawText ("THE CODEX", juce::Rectangle<float> (12.0f, 8.0f, 120.0f, 16.0f), juce::Justification::centredLeft, false);
    g.setFont (sk::rite::mono (9.5f));
    g.drawText (juce::String (panel.lay.nRing + panel.lay.nLane) + " / " + juce::String (kPlaces), juce::Rectangle<float> (w - 70.0f, 8.0f, 58.0f, 16.0f), juce::Justification::centredRight, false);

    const auto area = listArea();
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (area.toNearestInt());
        int placedD[4] = {}, totalD[4] = {};
        for (int inv = 0; inv < kNumInv; ++inv) { ++totalD[look::disciplineOf (inv)]; if (panel.lay.at[inv] >= 0) ++placedD[look::disciplineOf (inv)]; }

        // each discipline is a card (the family's card shape: chamfered corners, a hairline in the discipline's colour)
        {
            int first = -1;
            for (size_t i = 0; i <= entries.size(); ++i)
            {
                if (i < entries.size() && entries[i].kind != 0) continue;
                if (first >= 0)
                {
                    const float y0 = area.getY() + entries[(size_t) first].y - scroll, y1 = area.getY() + entries[i - 1].y + entries[i - 1].h - scroll + 1.0f;
                    const float x0 = 3.0f, x1 = w - 3.0f, k = 3.0f;
                    juce::Path card;
                    card.startNewSubPath (x0 + k, y0); card.lineTo (x1 - k, y0); card.lineTo (x1, y0 + k); card.lineTo (x1, y1 - k); card.lineTo (x1 - k, y1);
                    card.lineTo (x0 + k, y1); card.lineTo (x0, y1 - k); card.lineTo (x0, y0 + k); card.closeSubPath();
                    g.setColour (juce::Colours::white.withAlpha (0.025f));
                    g.fillPath (card);
                    g.setColour (look::disciplineColour (entries[(size_t) first].disc).withAlpha (0.28f));
                    g.strokePath (card, juce::PathStrokeType (1.0f));
                }
                first = i < entries.size() ? (int) i : -1;
            }
        }

        for (size_t i = 0; i < entries.size(); ++i)
        {
            const auto& e = entries[i];
            const float y = area.getY() + e.y - scroll;
            if (y + e.h < area.getY() || y > area.getBottom()) continue;
            const auto col = look::disciplineColour (e.disc);
            if (e.kind == 0)
            {
                g.setColour (col);
                g.fillPath (fx::diamond (3.5f), juce::AffineTransform::translation (16.0f, y + 12.0f));
                g.setFont (sk::rite::cinzel (10.0f).withExtraKerningFactor (0.2f));
                g.drawText (juce::String (kDisciplines[e.disc]).toUpperCase(), juce::Rectangle<float> (26.0f, y + 4.0f, 110.0f, 16.0f), juce::Justification::centredLeft, false);
                g.setColour (P.dim);
                g.setFont (sk::rite::mono (9.0f));
                g.drawText (juce::String (placedD[e.disc]) + " / " + juce::String (totalD[e.disc]), juce::Rectangle<float> (w - 60.0f, y + 4.0f, 48.0f, 16.0f), juce::Justification::centredRight, false);
                continue;
            }
            const int inv = e.inv;
            const int at = panel.lay.at[inv];
            const bool placed = at >= 0, isSel = panel.selInv == inv, hov = hover == (int) i;
            if (isSel)
            {
                g.setColour (look::kGold.withAlpha (0.10f));
                g.fillRect (2.0f, y, w - 4.0f, e.h);
                g.setColour (look::kGold);
                g.fillRect (2.0f, y + 2.0f, 3.0f, e.h - 4.0f);
            }
            else if (hov)
            {
                g.setColour (juce::Colours::white.withAlpha (0.04f));
                g.fillRect (2.0f, y, w - 4.0f, e.h);
            }
            const float alpha = (placed && ! isSel) ? (hov ? 0.8f : 0.55f) : 1.0f;
            const juce::Point<float> gc (21.0f, y + 15.0f);
            const float breath = 0.5f + 0.5f * std::sin (t * 1.4f + (float) inv * 0.9f);
            if (placed || hov) sk::rite::glow (g, gc, 15.0f, col, (placed ? 0.12f + 0.08f * breath : 0.0f) + (hov ? 0.1f : 0.0f));
            fx::drawGlyph (g, inv, gc, 8.5f, col, alpha * (0.8f + 0.2f * breath), (hov ? t * 1.2f : std::sin (t * 0.5f + (float) inv) * 0.15f));
            g.setColour ((isSel ? look::kGoldHi : P.ink).withAlpha (alpha));
            g.setFont (sk::rite::cinzel (10.5f).withExtraKerningFactor (0.05f));
            g.drawFittedText (juce::String (kInvNames[inv]).toUpperCase(), juce::Rectangle<int> (36, (int) y + 3, (int) w - 36 - 34, 14), juce::Justification::centredLeft, 1, 0.75f);
            g.setColour (P.dim.withAlpha (alpha));
            g.setFont (body (11.5f));
            g.drawText (kInvFns[inv], juce::Rectangle<float> (36.0f, y + 16.0f, w - 70.0f, 13.0f), juce::Justification::centredLeft, true);
            g.setColour (placed ? col.withAlpha (alpha) : (panel.pending >= 0 ? look::kGold : P.dim));
            g.setFont (sk::rite::mono (10.0f));
            g.drawText (placed ? placeTag (at) : juce::String ("+"), juce::Rectangle<float> (w - 40.0f, y, 30.0f, e.h), juce::Justification::centredRight, false);
        }
    }
    // the scrollbar
    if (contentH > area.getHeight())
    {
        const float h = area.getHeight() * area.getHeight() / contentH;
        const float y = area.getY() + (area.getHeight() - h) * (scroll / juce::jmax (1.0f, maxScroll()));
        g.setColour (P.line);
        g.fillRoundedRectangle (w - 5.0f, area.getY(), 2.0f, area.getHeight(), 1.0f);
        g.setColour (P.dim.withAlpha (0.8f));
        g.fillRoundedRectangle (w - 5.5f, y, 3.0f, h, 1.5f);
    }
}

void Codex::mouseMove (const juce::MouseEvent& e)
{
    const int h = entryAt (e.position);
    if (h != hover) { hover = h; repaint(); }
    const bool row = h >= 0 && entries[(size_t) h].kind == 1;
    setMouseCursor (row ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    if (! row) { panel.hint = {}; return; }
    const int inv = entries[(size_t) h].inv, at = panel.lay.at[inv];
    const juce::String nm (kInvNames[inv]);
    if (at >= 0) panel.hint = nm + " (" + kInvFns[inv] + ") stands at " + placeLong (at) + ". Click to open it.";
    else
    {
        const int tg = panel.nextTarget();
        panel.hint = tg >= 0 ? nm + " (" + kInvFns[inv] + "). " + kLore[inv] + " Click to call it to " + placeLong (tg) + "."
                             : nm + ": the Ritual is full. Send one away first.";
    }
}

void Codex::mouseExit (const juce::MouseEvent&) { hover = -1; panel.hint = {}; repaint(); }

void Codex::mouseDown (const juce::MouseEvent& e)
{
    const auto a = listArea();
    if (e.position.x > (float) getWidth() - 10.0f && contentH > a.getHeight() && a.contains (e.position))
    {
        dragBar = true; dragStartY = e.position.y; dragStartScroll = target;
        return;
    }
    const int h = entryAt (e.position);
    if (h >= 0 && entries[(size_t) h].kind == 1) panel.codexPick (entries[(size_t) h].inv);
    repaint();
}

void Codex::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragBar) return;
    const auto a = listArea();
    target = scroll = juce::jlimit (0.0f, maxScroll(), dragStartScroll + (e.position.y - dragStartY) * contentH / juce::jmax (1.0f, a.getHeight()));
    repaint();
}

void Codex::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    target = juce::jlimit (0.0f, maxScroll(), target - w.deltaY * 140.0f);
}

//==============================================================================
// The ring
Ring::Ring (RitualPanel& p) : panel (p)
{
    setOpaque (false);
    dot = fx::makeSoftDot (64);
    aurora.setSize (404.0f, 500.0f, 4.0f, centre());
    dust.init (0x2545f491u, 404.0f, 500.0f);
    conduit.addCentredArc (kCx, kCy, kR, kR, 0.0f, fx::deg (kInDeg), fx::deg (kInDeg + kArcDeg), true);
    laneArc.addCentredArc (kCx, kCy, kLaneR, kLaneR, 0.0f, fx::deg (145.0f), fx::deg (215.0f), true);
    runeOuter = fx::runeRing (163.0f, 30, 7.0f, 0x0a53c9e1u, 0.9f);
    runeInner = fx::runeRing (94.0f, 22, 5.5f, 0x003b2d17u, 0.8f);
    ticksOuter = fx::tickRing (172.0f, 144, 2.0f, 12, 0.8f);
    ticksInner = fx::tickRing (110.0f, 96, 1.8f, 8, 0.7f);
    nonagram = fx::star (86.0f, 9, 4, 0.8f);
    hexagram = fx::star (50.0f, 6, 2, 0.8f);
    selRunesRing = fx::runeRing (kNodeR + 15.0f, 12, 5.0f, 0x0077aa11u, 0.9f);
    selRunesLane = fx::runeRing (kLaneNodeR + 13.0f, 10, 4.2f, 0x000019c3u, 0.8f);
    crackPath = fx::cracks (0x000deca7u, 7);
    dia4 = fx::diamond (4.0f);
    dia3 = fx::diamond (3.0f);
    dia6 = fx::diamond (6.0f);
    for (size_t i = 0; i < comets.size(); ++i) comets[i] = (float) i / (float) comets.size() + rng.sym() * 0.01f;
    for (size_t i = 0; i < laneComets.size(); ++i) laneComets[i] = (float) i / (float) laneComets.size();
    for (auto& c : comets) c = juce::jlimit (0.0f, 0.999f, c);
}

juce::Point<float> Ring::sigilPos (int s) const
{
    const float d = 32.0f + (float) s * 296.0f / 7.0f + 3.5f * std::sin (time * 0.09f + (float) s * 0.8f);
    return fx::polar (centre(), kSigR + 2.0f * std::sin (time * 0.31f + (float) s * 1.3f), fx::deg (d));
}

int Ring::sigilTargetInv (int s, int k) const
{
    if (panel.live())
    {
        const int v = panel.view().sigTarget[s][k];
        return v >= 0 && v < kNumInv ? v : -1;
    }
    const int t = (int) std::lround (panel.proc.getParam (sigTargetParam (s, k)));
    return t >= 1 && t <= kNumTargets ? targetInv (t - 1) : -1;
}

bool Ring::bindPresent (int b) const
{
    return panel.lay.at[kBindDefs[b].from] >= 0 && panel.lay.at[kBindDefs[b].to] >= 0;
}

juce::Point<float> Ring::bindMid (int b, juce::Point<float>& a, juce::Point<float>& q, juce::Point<float>& z) const
{
    a = nfx[(size_t) kBindDefs[b].from].pos;
    z = nfx[(size_t) kBindDefs[b].to].pos;
    const auto c = centre();
    const juce::Point<float> mid ((a.x + z.x) * 0.5f, (a.y + z.y) * 0.5f);
    q = { c.x + (mid.x - c.x) * 0.2f, c.y + (mid.y - c.y) * 0.2f };
    return fx::quad (a, q, z, 0.5f);
}

int Ring::placeAt (juce::Point<float> p) const
{
    for (int k = 0; k < kPlaces; ++k)
        if (p.getDistanceFrom (placePos (k)) < nodeR (k) + 6.0f) return k;
    return -1;
}

int Ring::bindAt (juce::Point<float> p) const
{
    int best = -1;
    for (int b = 0; b < kBinds; ++b)
    {
        if (! bindPresent (b)) continue;
        juce::Point<float> a, q, z;
        if (p.getDistanceFrom (bindMid (b, a, q, z)) < 7.5f)
        {
            const bool hot = panel.selInv == kBindDefs[b].from || panel.selInv == kBindDefs[b].to;
            if (hot) return b;
            if (best < 0) best = b;
        }
    }
    return best;
}

int Ring::sigilAt (juce::Point<float> p) const
{
    for (int s = 0; s < kSigils; ++s)
        if (p.getDistanceFrom (sigilPos (s)) < 15.0f) return s;
    return -1;
}

//------------------------------------------------------------------------------
void Ring::wave (juce::Point<float> p, float r0, float grow, float dur, juce::Colour c)
{
    for (auto& w : waves)
        if (w.t >= 1.0f) { w.pos = p; w.r0 = r0; w.grow = grow; w.dur = dur; w.t = 0.0f; w.argb = c.getARGB(); return; }
}

void Ring::sparksAt (juce::Point<float> p, juce::Colour c, int n, float speed)
{
    if (! sk::motion::on()) n = (n + 2) / 3;
    for (int i = 0; i < n; ++i)
    {
        const float a = rng.next() * kTwoPi, sp = speed * (0.4f + rng.next() * 0.8f);
        parts.spawn (p.x, p.y, std::sin (a) * sp, -std::cos (a) * sp, 0.35f + rng.next() * 0.4f, 0.9f + rng.next() * 0.8f, c, fx::kSpark, 3.0f);
    }
}

void Ring::burst (int inv, juce::Point<float> p, float r, int count)
{
    const auto col = look::invColour (inv);
    const int n = sk::motion::on() ? count : count / 3;
    for (int i = 0; i < n; ++i)
    {
        const float a = rng.next() * kTwoPi, sp = 50.0f + rng.next() * 130.0f;
        parts.spawn (p.x + std::sin (a) * r * 0.6f, p.y - std::cos (a) * r * 0.6f, std::sin (a) * sp, -std::cos (a) * sp,
                     0.45f + rng.next() * 0.6f, 1.0f + rng.next() * 1.3f, i % 3 == 0 ? look::kGoldHi : col, fx::kSpark, 2.6f);
    }
    for (int i = 0; i < 5; ++i)
        parts.spawn (p.x + rng.sym() * r * 1.6f, p.y + rng.sym() * r * 1.6f, 0.0f, 0.0f, 0.6f + rng.next() * 0.5f, 1.5f, col.brighter (0.4f), fx::kGlint, 0.0f);
    wave (p, r, 46.0f, 0.7f, col);
    wave (p, r * 0.6f, 26.0f, 0.45f, look::kGoldHi);
    nfx[(size_t) inv].flash = 1.0f;
}

void Ring::dissolve (int inv, juce::Point<float> p, float r)
{
    for (auto& gh : ghosts)
        if (gh.t >= 1.0f) { gh.inv = inv; gh.pos = p; gh.t = 0.0f; gh.r = r; break; }
    const auto col = look::invColour (inv);
    const int n = sk::motion::on() ? 34 : 12;
    for (int i = 0; i < n; ++i)
    {
        const float a = rng.next() * kTwoPi, rr = rng.next() * r;
        parts.spawn (p.x + std::sin (a) * rr, p.y - std::cos (a) * rr, rng.sym() * 40.0f, rng.sym() * 40.0f,
                     1.1f + rng.next() * 0.9f, 1.0f + rng.next(), col.withAlpha (0.9f), fx::kMote, 0.8f);
    }
}

void Ring::materialiseAll (float stagger)
{
    int order = 0;
    for (int k = 0; k < kPlaces; ++k)
    {
        const int inv = panel.lay.inv[k];
        if (inv < 0) continue;
        auto& f = nfx[(size_t) inv];
        f.pos = placePos (k);
        f.init = true;
        f.birth = -0.0001f - stagger * (float) order++;
    }
}

void Ring::rollFx()
{
    runeBoost = 1.0f;
    ringFlash = 1.0f;
    materialiseAll (0.075f);
    wave (centre(), kR - 10.0f, 60.0f, 0.9f, look::kGoldHi);
    wave (centre(), 30.0f, 90.0f, 1.1f, look::kTeal);
}

void Ring::purifyFx()
{
    purify = 1.0f;
    const int at = panel.lay.at[iCorr];
    if (at < 0) return;
    const auto p = nfx[(size_t) iCorr].pos;
    for (int i = 0; i < 24; ++i)
        parts.spawn (p.x + rng.sym() * 12.0f, p.y + rng.sym() * 12.0f, rng.sym() * 30.0f, -40.0f - rng.next() * 60.0f,
                     0.7f + rng.next() * 0.6f, 1.1f + rng.next(), i % 2 ? juce::Colour (0xffd9fff6) : look::kTeal, fx::kSpark, 1.2f);
    wave (p, nodeR (at), 40.0f, 0.7f, juce::Colour (0xffd9fff6));
}

void Ring::detectEvents()
{
    const auto& L = panel.lay;
    if (! haveLast) { materialiseAll (0.09f); last = L; haveLast = true; return; }
    if (L.sameAs (last)) return;
    int changes = 0;
    for (int k = 0; k < kPlaces; ++k) if (L.raw[k] != last.raw[k]) ++changes;
    const bool big = panel.rolling > 0.0f || changes >= 3;
    for (int inv = 0; inv < kNumInv; ++inv)
    {
        const bool was = last.at[inv] >= 0, now = L.at[inv] >= 0;
        if (was && ! now) dissolve (inv, nfx[(size_t) inv].pos, nodeR (last.at[inv]));
        else if (! was && now && ! big)
        {
            auto& f = nfx[(size_t) inv];
            f.pos = placePos (L.at[inv]);
            f.init = true;
            f.birth = -0.0001f;
        }
    }
    if (big) { materialiseAll (0.07f); ringFlash = juce::jmax (ringFlash, 0.6f); runeBoost = juce::jmax (runeBoost, 0.5f); }
    last = L;
}

//------------------------------------------------------------------------------
void Ring::frame (float dt)
{
    time += dt;
    ++frameNo;
    const bool lv = panel.live();
    const auto& v = panel.view();
    const float mo = sk::motion::on() ? 1.0f : 0.3f;
    const bool byp = panel.bypassed();
    const auto c = centre();

    level = fx::approach (level, lv ? fx::clamp01 (v.inLevel) : 0.0f, 9.0f, dt);
    outLevel = fx::approach (outLevel, lv ? fx::clamp01 (v.outLevel) : 0.0f, 9.0f, dt);
    grSm = fx::approach (grSm, lv ? fx::clamp01 (v.gr) : 0.0f, 10.0f, dt);
    rotSm = fx::approach (rotSm, lv ? fx::clamp01 (v.rot) : 0.0f, 4.0f, dt);

    // the beat: a pulse round the whole path on every beat while the host plays, every bar otherwise
    float beat;
    if (lv) beat = fx::clamp01 (v.beat);
    else
    {
        freeBeat += dt * (float) (juce::jlimit (20.0f, 300.0f, panel.proc.getParam (pBpm)) / 60.0f);
        beat = freeBeat - std::floor (freeBeat);
    }
    const bool playing = lv && v.playing;
    if (beat + 0.5f < lastBeat)
    {
        ++beatCount;
        beatGlow = 1.0f;
        if (! byp && (playing || beatCount % 4 == 0))
            for (auto& pu : pulses)
                if (pu.u > 1.0f) { pu.u = 0.0f; pu.amp = playing ? 1.0f : 0.45f; break; }
    }
    lastBeat = beat;

    runeBoost = fx::approach (runeBoost, 0.0f, 1.3f, dt);
    ringFlash = fx::approach (ringFlash, 0.0f, 2.2f, dt);
    beatGlow = fx::approach (beatGlow, 0.0f, 5.0f, dt);
    purify = fx::approach (purify, 0.0f, 2.0f, dt);
    const float spin = (1.0f + 14.0f * runeBoost) * mo;
    runeA += dt * 0.035f * spin;
    runeB -= dt * 0.05f * spin;
    tickA -= dt * 0.02f * spin;
    starA += dt * (0.03f + 0.25f * level) * spin;
    hexA -= dt * 0.045f * spin;

    detectEvents();
    const auto& L = panel.lay;

    // the Invocations
    for (int inv = 0; inv < kNumInv; ++inv)
    {
        auto& f = nfx[(size_t) inv];
        f.flash = fx::approach (f.flash, 0.0f, 4.0f, dt);
        f.flare = fx::approach (f.flare, 0.0f, 3.5f, dt);
        f.flareCool -= dt;
        const int at = L.at[inv];
        if (at < 0) { f.init = false; continue; }
        const auto tp = placePos (at);
        if (! f.init) { f.pos = tp; f.init = true; }
        f.pos.x = fx::approach (f.pos.x, tp.x, 11.0f, dt);
        f.pos.y = fx::approach (f.pos.y, tp.y, 11.0f, dt);
        const float b0 = f.birth;
        f.birth += dt;
        if (b0 < 0.0f && f.birth >= 0.0f) burst (inv, tp, nodeR (at), 26);
        f.lift = fx::approach (f.lift, (hoverPlace == at && ! dragging) ? 1.0f : 0.0f, 14.0f, dt);
        f.sel = fx::approach (f.sel, panel.selInv == inv ? 1.0f : 0.0f, 10.0f, dt);
        for (int k = 0; k < 2; ++k) f.om[k] = fx::approach (f.om[k], panel.omen (inv, k), 16.0f, dt);
        const float o0 = panel.omen (inv, 0);
        f.slow = fx::approach (f.slow, o0, 2.5f, dt);
        if (o0 - f.slow > 0.2f && f.flareCool <= 0.0f && ! byp && f.birth > 0.5f)
        {
            f.flare = 1.0f; f.flareCool = 0.4f;
            sparksAt (f.pos, look::invColour (inv), 6, 70.0f);
        }
        if (inv == iCorr && rotSm > 0.04f && rng.next() < rotSm * 9.0f * dt * mo)
        {
            const float a = rng.next() * kTwoPi, rr = rng.next() * nodeR (at);
            const bool ember = rng.next() < 0.3f;
            parts.spawn (f.pos.x + std::sin (a) * rr, f.pos.y - std::cos (a) * rr, rng.sym() * 8.0f, -6.0f - rng.next() * 10.0f,
                         1.2f + rng.next(), 0.9f + rng.next() * 0.8f, ember ? juce::Colour (0xffe0763a) : juce::Colour (0xcc8a8478), fx::kAsh, 0.6f);
        }
    }
    for (auto& gh : ghosts) if (gh.t < 1.0f) gh.t += dt / 0.5f;
    for (auto& w : waves) if (w.t < 1.0f) w.t += dt / w.dur;

    // the flow round the conduit
    const float flow = byp ? 0.0f : (0.03f + 0.32f * level) * mo;
    for (size_t i = 0; i < comets.size(); ++i)
    {
        comets[i] += flow * dt * (0.75f + 0.5f * (float) ((i * 7) % 5) / 4.0f);
        if (comets[i] >= 1.0f) comets[i] -= 1.0f;
    }
    for (size_t i = 0; i < laneComets.size(); ++i)
    {
        laneComets[i] += flow * 2.2f * dt * (0.8f + 0.1f * (float) (i % 3));
        if (laneComets[i] >= 1.0f) laneComets[i] -= 1.0f;
    }
    for (auto& pu : pulses)
    {
        if (pu.u > 1.0f) continue;
        const float u0 = pu.u;
        pu.u += dt / 1.05f;
        for (int k = 0; k < kPlaces; ++k)
        {
            const int inv = L.inv[k];
            if (inv < 0) continue;
            const float uk = k < kSlots ? (placeDeg (k) - kInDeg) / kArcDeg : (float) (k - kSlots) * 0.5f;
            if (u0 <= uk && pu.u > uk)
            {
                auto& f = nfx[(size_t) inv];
                f.flash = juce::jmax (f.flash, pu.amp);
                sparksAt (f.pos, look::invColour (inv), (int) (4.0f + 6.0f * pu.amp), 90.0f * pu.amp);
            }
        }
        if (pu.u > 1.0f) sparksAt (fx::polar (c, kR, fx::deg (kInDeg + kArcDeg)), look::kGoldHi, 6, 60.0f);
    }

    // Bindings: a discharge when one comes alive
    for (int b = 0; b < kBinds; ++b)
    {
        const bool on = bindPresent (b) && panel.proc.getParam (pBind0 + b) > 0.5f;
        if (on && ! bindWasOn[(size_t) b] && frameNo > 2)
        {
            bindFlash[(size_t) b] = 1.0f;
            juce::Point<float> a, q, z;
            bindMid (b, a, q, z);
            for (int i = 0; i < 16; ++i)
            {
                const auto pt = fx::quad (a, q, z, (float) i / 15.0f);
                parts.spawn (pt.x, pt.y, rng.sym() * 45.0f, rng.sym() * 45.0f, 0.4f + rng.next() * 0.4f, 1.0f + rng.next() * 0.6f,
                             i % 2 ? look::kVioletHi : look::kGoldHi, fx::kSpark, 3.0f);
            }
        }
        bindWasOn[(size_t) b] = on;
        bindFlash[(size_t) b] = fx::approach (bindFlash[(size_t) b], 0.0f, 2.2f, dt);
    }

    // Sigils: a burst at their targets when they peak
    for (int s = 0; s < kSigils; ++s)
    {
        const float prev = sigSm[(size_t) s];
        sigSm[(size_t) s] = fx::approach (sigSm[(size_t) s], lv ? fx::clamp01 (v.sig[s]) : 0.0f, 14.0f, dt);
        if (prev < 0.8f && sigSm[(size_t) s] >= 0.8f && ! byp)
            for (int k = 0; k < 3; ++k)
            {
                const int ti = sigilTargetInv (s, k);
                if (ti >= 0 && L.at[ti] >= 0) sparksAt (nfx[(size_t) ti].pos, look::kVioletHi, 4, 50.0f);
            }
    }

    parts.update (dt, c);
    const juce::Point<float> want = mouseIn ? juce::Point<float> ((mouse.x - c.x) * -0.05f, (mouse.y - c.y) * -0.05f) : juce::Point<float>();
    parallax.x = fx::approach (parallax.x, want.x * mo, 3.0f, dt);
    parallax.y = fx::approach (parallax.y, want.y * mo, 3.0f, dt);
    focusAmt = fx::approach (focusAmt, focusTitle.isNotEmpty() ? 1.0f : 0.0f, 10.0f, dt);

    if ((frameNo & 1) == 0)
    {
        float bands[8];
        for (int i = 0; i < 8; ++i) bands[i] = lv ? fx::clamp01 (v.bands[i]) : 0.0f;
        aurora.render (time * mo + 3.0f, bands, byp ? 0.0f : outLevel, ringFlash);
    }
    repaint();
}

//------------------------------------------------------------------------------
void Ring::buildStatic (float scale)
{
    staticScale = scale;
    const int w = juce::jmax (1, juce::roundToInt ((float) getWidth() * scale)), h = juce::jmax (1, juce::roundToInt ((float) getHeight() * scale));
    staticLayer = juce::Image (juce::Image::ARGB, w, h, true);
    juce::Graphics g (staticLayer);
    g.addTransform (juce::AffineTransform::scale (scale));
    const auto c = centre();
    {
        juce::ColourGradient gr (look::kTeal.withAlpha (0.08f), c.x, c.y, look::kTeal.withAlpha (0.0f), c.x + 230.0f, c.y, true);
        gr.addColour (0.55, look::kViolet.withAlpha (0.045f));
        g.setGradientFill (gr);
        g.fillEllipse (c.x - 230.0f, c.y - 230.0f, 460.0f, 460.0f);
    }
    g.setColour (look::kGold.withAlpha (0.09f));
    g.drawEllipse (c.x - kR, c.y - kR, kR * 2.0f, kR * 2.0f, 1.0f);
    g.setColour (look::kTeal.withAlpha (0.06f));
    g.strokePath (conduit, juce::PathStrokeType (11.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (look::kTeal.withAlpha (0.10f));
    g.strokePath (conduit, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (look::kGold.withAlpha (0.14f));
    for (int i = 0; i < 120; ++i)
    {
        const auto q = fx::polar (c, kSigR, kTwoPi * (float) i / 120.0f);
        g.fillEllipse (q.x - 0.6f, q.y - 0.6f, 1.2f, 1.2f);
    }
    g.setColour (look::kTeal.withAlpha (0.08f));
    g.strokePath (laneArc, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    for (float d : { 18.5f, 341.5f })
    {
        g.setColour (look::kGold.withAlpha (0.28f));
        g.drawLine (juce::Line<float> (fx::polar (c, kR - 7.0f, fx::deg (d)), fx::polar (c, kR + 7.0f, fx::deg (d))), 1.0f);
    }
    g.setColour (look::kLine.withAlpha (0.55f));
    g.drawEllipse (c.x - 102.0f, c.y - 102.0f, 204.0f, 204.0f, 0.7f);
    g.drawEllipse (c.x - 178.0f, c.y - 178.0f, 356.0f, 356.0f, 0.7f);
}

void Ring::label (juce::Graphics& g, const juce::String& s, juce::Point<float> at, juce::Colour c, float h, float w)
{
    g.setFont (sk::rite::cinzel (h).withExtraKerningFactor (0.1f));
    const juce::Rectangle<float> r (at.x - w * 0.5f, at.y - h * 0.7f, w, h * 1.4f);
    g.setColour (juce::Colours::black.withAlpha (0.7f * c.getFloatAlpha()));
    g.drawText (s, r.translated (0.0f, 1.0f), juce::Justification::centred, false);
    g.setColour (c);
    g.drawText (s, r, juce::Justification::centred, false);
}

void Ring::drawGeometry (juce::Graphics& g)
{
    const auto c = centre();
    auto tr = [&c] (float a) { return juce::AffineTransform::rotation (a).translated (c.x, c.y); };
    fx::soft (g, dot, c.x, c.y, 80.0f + 40.0f * level, look::kTeal.withAlpha (0.04f + 0.16f * level + 0.1f * ringFlash));
    g.setColour (look::kTeal.withAlpha (0.06f + 0.22f * level + 0.25f * ringFlash));
    g.fillPath (nonagram, tr (starA));
    g.setColour (look::kViolet.withAlpha (0.07f + 0.2f * level));
    g.fillPath (hexagram, tr (hexA));
    g.setColour (look::kGold.withAlpha (0.10f + 0.10f * level + 0.35f * runeBoost));
    g.fillPath (runeInner, tr (runeB));
    g.setColour (look::kGold.withAlpha (0.14f + 0.14f * outLevel + 0.45f * runeBoost));
    g.fillPath (runeOuter, tr (runeA));
    g.setColour (look::kDim.withAlpha (0.20f + 0.35f * beatGlow));
    g.fillPath (ticksOuter, tr (tickA));
    g.setColour (look::kDim.withAlpha (0.14f + 0.15f * beatGlow));
    g.fillPath (ticksInner, tr (-tickA * 1.6f));
}

void Ring::drawConduit (juce::Graphics& g)
{
    const auto c = centre();
    const float br = panel.bypassed() ? 0.35f : 1.0f;
    g.setColour (look::kTeal.withAlpha ((0.10f + 0.24f * level) * br));
    g.strokePath (conduit, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colour (0xff6fe0d0).withAlpha ((0.45f + 0.45f * level) * br));
    g.strokePath (conduit, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // two strands woven round it, faster and wider with the level
    strandA.clear(); strandB.clear();
    const int n = 120;
    const float amp = 2.0f + 3.5f * level, ph = time * (1.2f + 3.0f * level);
    for (int i = 0; i <= n; ++i)
    {
        const float u = (float) i / (float) n, a = fx::deg (kInDeg + u * kArcDeg);
        const float w = std::sin (u * 60.0f - ph) * amp * std::sin (u * kPi);
        const auto pA = fx::polar (c, kR + w, a), pB = fx::polar (c, kR - w, a);
        if (i == 0) { strandA.startNewSubPath (pA); strandB.startNewSubPath (pB); }
        else { strandA.lineTo (pA); strandB.lineTo (pB); }
    }
    g.setColour (juce::Colour (0xffa8f0e4).withAlpha ((0.12f + 0.3f * level) * br));
    g.strokePath (strandA, juce::PathStrokeType (0.8f));
    g.setColour (look::kVioletHi.withAlpha ((0.10f + 0.25f * level) * br));
    g.strokePath (strandB, juce::PathStrokeType (0.8f));

    // Suppression holding the whole Ritual back: the path darkens
    if (grSm > 0.01f && panel.lay.at[iSupp] >= 0 && (! panel.live() || panel.view().suppTarget < 0))
    {
        g.setColour (juce::Colours::black.withAlpha (juce::jmin (0.6f, grSm * 0.8f)));
        g.strokePath (conduit, juce::PathStrokeType (14.0f));
    }

    // comets with trails
    const juce::Colour head (0xffd9fff6);
    const float trail = 0.004f + 0.01f * level;
    for (size_t i = 0; i < comets.size(); ++i)
    {
        const float u = comets[i];
        const float a = (0.18f + 0.6f * level) * br * (0.3f + 0.7f * std::sin (u * kPi));
        for (int k = 3; k >= 1; --k)
        {
            const float uu = u - (float) k * trail;
            if (uu < 0.0f) continue;
            const auto q = fx::polar (c, kR, fx::deg (kInDeg + uu * kArcDeg));
            const float r = 1.3f - 0.25f * (float) k;
            g.setColour (head.withAlpha (a * (0.5f - 0.12f * (float) k)));
            g.fillEllipse (q.x - r, q.y - r, r * 2.0f, r * 2.0f);
        }
        const auto p = fx::polar (c, kR, fx::deg (kInDeg + u * kArcDeg));
        fx::soft (g, dot, p.x, p.y, 4.0f + 3.0f * level, look::kTeal.withAlpha (a * 0.6f));
        g.setColour (head.withAlpha (a));
        g.fillEllipse (p.x - 1.4f, p.y - 1.4f, 2.8f, 2.8f);
    }

    // the parallel lane
    const bool lane = panel.lay.nLane > 0;
    g.setColour ((lane ? look::kTeal.withAlpha (0.4f * br) : look::kLine.withAlpha (0.6f)));
    g.strokePath (laneArc, juce::PathStrokeType (lane ? 1.2f : 0.8f));
    if (lane)
        for (auto u : laneComets)
        {
            const auto p = fx::polar (c, kLaneR, fx::deg (215.0f - u * 70.0f));
            const float a = (0.2f + 0.6f * level) * br * std::sin (u * kPi);
            fx::soft (g, dot, p.x, p.y, 3.5f, look::kTeal.withAlpha (a * 0.6f));
            g.setColour (head.withAlpha (a));
            g.fillEllipse (p.x - 1.1f, p.y - 1.1f, 2.2f, 2.2f);
        }
    label (g, "PARALLEL LANE", { c.x, c.y + 102.0f }, look::kDim.withAlpha (0.85f), 9.0f);

    // the beat pulses: a bright head with a long tail
    for (const auto& pu : pulses)
    {
        if (pu.u > 1.0f) continue;
        for (int k = 10; k >= 0; --k)
        {
            const float uu = pu.u - (float) k * 0.008f;
            if (uu < 0.0f) continue;
            const auto q = fx::polar (c, kR, fx::deg (kInDeg + uu * kArcDeg));
            fx::soft (g, dot, q.x, q.y, 10.0f - 0.6f * (float) k, look::kGoldHi.withAlpha (pu.amp * 0.5f * (1.0f - (float) k / 11.0f)));
        }
        const auto p = fx::polar (c, kR, fx::deg (kInDeg + pu.u * kArcDeg));
        fx::soft (g, dot, p.x, p.y, 18.0f, look::kGold.withAlpha (0.25f * pu.amp));
        g.setColour (juce::Colours::white.withAlpha (pu.amp));
        g.fillEllipse (p.x - 2.4f, p.y - 2.4f, 4.8f, 4.8f);
        if (lane)
        {
            const auto lp = fx::polar (c, kLaneR, fx::deg (215.0f - pu.u * 70.0f));
            fx::soft (g, dot, lp.x, lp.y, 8.0f, look::kGoldHi.withAlpha (0.45f * pu.amp));
        }
    }
}

void Ring::drawBindings (juce::Graphics& g)
{
    const int selI = panel.selInv;
    for (int pass = 0; pass < 2; ++pass)
        for (int b = 0; b < kBinds; ++b)
        {
            if (! bindPresent (b)) continue;
            const auto& d = kBindDefs[b];
            if (nfx[(size_t) d.from].birth < 0.2f || nfx[(size_t) d.to].birth < 0.2f) continue;
            const bool hot = hoverBind == b || selI == d.from || selI == d.to;
            if ((pass == 1) != hot) continue;
            const bool on = panel.proc.getParam (pBind0 + b) > 0.5f;
            juce::Point<float> a, q, z;
            const auto mid = bindMid (b, a, q, z);
            const float strength = 0.35f + 0.65f * nfx[(size_t) d.from].om[0];
            tmp.clear();
            tmp.startNewSubPath (a);
            tmp.quadraticTo (q, z);
            if (hot)
            {
                if (on)
                {
                    g.setColour (look::kViolet.withAlpha (0.22f));
                    g.strokePath (tmp, juce::PathStrokeType (4.0f));
                    g.setColour (look::kVioletHi.withAlpha (0.85f));
                    g.strokePath (tmp, juce::PathStrokeType (1.4f));
                }
                else
                {
                    g.setColour (look::kDim.withAlpha (0.45f));
                    for (int i = 1; i < 24; ++i)
                    {
                        const auto pt = fx::quad (a, q, z, (float) i / 24.0f);
                        g.fillEllipse (pt.x - 0.8f, pt.y - 0.8f, 1.6f, 1.6f);
                    }
                }
            }
            else if (on)
            {
                g.setColour (look::kViolet.withAlpha (0.13f));
                g.strokePath (tmp, juce::PathStrokeType (1.0f));
            }
            if (on && ! panel.bypassed())
            {
                const int n = hot ? 5 : 2;
                for (int i = 0; i < n; ++i)
                {
                    const float u = std::fmod (time * (0.22f + 0.3f * strength) + (float) i / (float) n + (float) b * 0.13f, 1.0f);
                    const auto pt = fx::quad (a, q, z, u);
                    const float al = (hot ? 0.95f : 0.35f) * strength * std::sin (u * kPi);
                    fx::soft (g, dot, pt.x, pt.y, hot ? 5.0f : 3.5f, look::kVioletHi.withAlpha (al * 0.6f));
                    g.setColour (juce::Colours::white.withAlpha (al));
                    g.fillEllipse (pt.x - 1.1f, pt.y - 1.1f, 2.2f, 2.2f);
                }
            }
            const float fl = bindFlash[(size_t) b];
            if (fl > 0.01f)
            {
                g.setColour (look::kGoldHi.withAlpha (fl * 0.9f));
                g.strokePath (tmp, juce::PathStrokeType (1.0f + 2.5f * fl));
                const float wr = 6.0f + (1.0f - fl) * 22.0f;
                g.drawEllipse (mid.x - wr, mid.y - wr, wr * 2.0f, wr * 2.0f, 1.2f);
            }
            // the diamond (click to switch)
            const auto tr = juce::AffineTransform::translation (mid.x, mid.y);
            const auto& dp = hoverBind == b ? dia6 : (hot ? dia4 : dia3);
            if (on && hot) fx::soft (g, dot, mid.x, mid.y, 10.0f + 8.0f * fl, look::kGold.withAlpha (0.3f + 0.5f * fl));
            g.setColour (look::kBg);
            g.fillPath (dp, tr);
            g.setColour (on ? (hot ? look::kGoldHi : look::kGold.withAlpha (0.55f)) : look::kDim.withAlpha (hot ? 0.8f : 0.3f));
            g.strokePath (dp, juce::PathStrokeType (hoverBind == b ? 1.6f : 1.1f), tr);
            if (on)
            {
                const float ir = hot ? 1.5f : 1.0f;
                g.fillEllipse (mid.x - ir, mid.y - ir, ir * 2.0f, ir * 2.0f);
            }
        }
}

void Ring::drawSigils (juce::Graphics& g)
{
    const auto c = centre();
    const bool byp = panel.bypassed();
    for (int s = 0; s < kSigils; ++s)
    {
        const auto p = sigilPos (s);
        const float sm = sigSm[(size_t) s];
        bool used = false;
        for (int k = 0; k < 3; ++k)
            if ((int) std::lround (panel.proc.getParam (sigTargetParam (s, k))) > 0 && std::abs (panel.proc.getParam (sigDepthParam (s, k))) > 0.5f) used = true;
        const bool hov = hoverSigil == s;

        // threads into the targets, with sparks thrown along them
        const juce::Point<float> ctrl (c.x + (p.x - c.x) * 0.55f, c.y + (p.y - c.y) * 0.55f);
        for (int k = 0; k < 3; ++k)
        {
            const int ti = sigilTargetInv (s, k);
            if (ti < 0 || panel.lay.at[ti] < 0 || nfx[(size_t) ti].birth < 0.2f) continue;
            const auto np = nfx[(size_t) ti].pos;
            const bool hot = panel.selInv == ti || hov;
            tmp.clear();
            tmp.startNewSubPath (p);
            tmp.quadraticTo (ctrl, np);
            g.setColour (look::kViolet.withAlpha (hot ? 0.55f : 0.13f));
            g.strokePath (tmp, juce::PathStrokeType (hot ? 1.3f : 0.9f));
            if (byp) continue;
            for (int i = 0; i < 3; ++i)
            {
                const float u = std::fmod (time * (0.3f + 0.6f * sm) + (float) i / 3.0f + (float) s * 0.17f + (float) k * 0.31f, 1.0f);
                const float al = (0.15f + 0.85f * sm) * (hot ? 1.0f : 0.5f) * std::sin (u * kPi);
                for (int tlen = 2; tlen >= 0; --tlen)
                {
                    const auto pt = fx::quad (p, ctrl, np, juce::jmax (0.0f, u - (float) tlen * 0.025f));
                    const float r = 1.3f - 0.3f * (float) tlen;
                    g.setColour (look::kVioletHi.withAlpha (al * (1.0f - 0.3f * (float) tlen)));
                    g.fillEllipse (pt.x - r, pt.y - r, r * 2.0f, r * 2.0f);
                }
                const auto hp = fx::quad (p, ctrl, np, u);
                fx::soft (g, dot, hp.x, hp.y, 4.5f, look::kViolet.withAlpha (al * 0.5f));
            }
        }

        // the orb
        fx::soft (g, dot, p.x, p.y, 22.0f, look::kViolet.withAlpha ((used ? 0.10f + 0.35f * sm : 0.04f) + (hov ? 0.12f : 0.0f)));
        g.setColour (juce::Colour (0xf20c0914));
        g.fillEllipse (p.x - 11.0f, p.y - 11.0f, 22.0f, 22.0f);
        g.setColour ((hov ? look::kVioletHi : look::kViolet).withAlpha (used || hov ? 0.95f : 0.45f));
        g.drawEllipse (p.x - 11.0f, p.y - 11.0f, 22.0f, 22.0f, hov ? 1.8f : 1.1f);
        g.setColour (look::kViolet.withAlpha (0.18f));
        g.drawEllipse (p.x - 14.5f, p.y - 14.5f, 29.0f, 29.0f, 1.0f);
        sk::rite::arc (g, p, 14.5f, 0.0f, kTwoPi * juce::jlimit (0.01f, 1.0f, sm), look::kVioletHi.withAlpha (used ? 0.9f : 0.35f), 1.8f);
        if (used)
        {
            const float ra = time * (0.4f + 0.8f * sm) + (float) s;
            for (int i = 0; i < 8; ++i)
            {
                const float a = ra + kTwoPi * (float) i / 8.0f;
                g.setColour (look::kViolet.withAlpha (0.45f));
                g.drawLine (juce::Line<float> (fx::polar (p, 17.0f, a), fx::polar (p, 19.0f, a)), 0.8f);
            }
        }
        g.setColour (hov || used ? look::kVioletHi : look::kViolet);
        g.setFont (sk::rite::cinzel (11.0f));
        g.drawText (juce::String::charToString ((juce::juce_wchar) kSigilNames[s][0]), juce::Rectangle<float> (p.x - 10.0f, p.y - 7.0f, 20.0f, 14.0f), juce::Justification::centred, false);
    }
}

void Ring::drawEmpty (juce::Graphics& g, int k)
{
    const auto p = placePos (k);
    const float r = nodeR (k);
    const bool pend = panel.pending == k, hov = hoverPlace == k || (dragging && placeAt (dragPos) == k);
    const bool sel = panel.selPlace == k && panel.selInv < 0;
    if (hov) fx::soft (g, dot, p.x, p.y, r * 2.2f, look::kTeal.withAlpha (0.12f));
    g.setColour (look::kBg.withAlpha (0.6f));
    g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
    g.setColour (look::kLine.brighter (hov ? 0.8f : 0.25f).withAlpha (0.95f));
    g.drawEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f, 1.0f);
    g.setColour (look::kDim.withAlpha (hov || pend ? 0.9f : 0.42f));
    g.drawLine (p.x - r * 0.3f, p.y, p.x + r * 0.3f, p.y, 1.1f);
    g.drawLine (p.x, p.y - r * 0.3f, p.x, p.y + r * 0.3f, 1.1f);
    if (pend || sel)
    {
        fx::soft (g, dot, p.x, p.y, r * 2.4f, look::kGold.withAlpha (0.12f + 0.08f * std::sin (time * 4.0f)));
        const float pr = r + 3.5f;
        for (int i = 0; i < 10; ++i)
        {
            const float a0 = time * 0.9f + kTwoPi * (float) i / 10.0f;
            sk::rite::arc (g, p, pr, a0, a0 + 0.36f, look::kGold.withAlpha (pend ? 0.95f : 0.5f), 1.5f);
        }
    }
}

void Ring::drawNode (juce::Graphics& g, int k, int inv, juce::Point<float> p, float alphaMul)
{
    const auto& f = nfx[(size_t) inv];
    if (f.birth < 0.0f) return;
    const float m = fx::backOut (f.birth / 0.45f), a = fx::clamp01 (f.birth / 0.22f) * alphaMul;
    if (a <= 0.01f) return;
    const float baseR = nodeR (k);
    const float breath = 0.5f + 0.5f * std::sin (time * 1.3f + (float) inv * 0.7f);
    const float rr = baseR * m * (1.0f + 0.09f * f.lift + 0.05f * f.sel + 0.06f * f.flash);
    const auto col = look::invColour (inv);
    const bool isSel = panel.selInv == inv;
    const float energy = 0.25f + 0.5f * f.om[0] + 0.35f * level;
    const float br = panel.bypassed() ? 0.5f : 1.0f;

    fx::soft (g, dot, p.x, p.y, rr * (2.7f + 0.25f * breath), col.withAlpha (a * br * (0.13f + 0.2f * energy + 0.35f * f.flash)));
    if (f.sel > 0.01f) fx::soft (g, dot, p.x, p.y, rr * 3.4f, look::kGold.withAlpha (a * 0.16f * f.sel));
    g.setColour (juce::Colour (0xff070b0d).withAlpha (a * 0.96f));
    g.fillEllipse (p.x - rr, p.y - rr, rr * 2.0f, rr * 2.0f);
    fx::soft (g, dot, p.x, p.y, rr * 0.95f, col.withAlpha (a * (0.08f + 0.16f * f.om[0] + 0.25f * f.flash)));

    // Decay's rot: glowing cracks and ash
    if (inv == iCorr && rotSm > 0.02f)
    {
        fx::soft (g, dot, p.x, p.y, rr * 1.4f, juce::Colour (0xffe0763a).withAlpha (a * 0.18f * rotSm));
        g.setColour (juce::Colour (0xffe0763a).withAlpha (a * juce::jmin (1.0f, rotSm * 1.2f)));
        g.strokePath (crackPath, juce::PathStrokeType (0.6f + 1.0f * rotSm), juce::AffineTransform::scale (rr * 0.92f).translated (p.x, p.y));
    }
    if (inv == iCorr && purify > 0.01f) fx::soft (g, dot, p.x, p.y, rr * 2.2f, juce::Colour (0xffd9fff6).withAlpha (a * 0.5f * purify));

    // held back by Suppression: a dark ring closes in
    if (grSm > 0.01f && panel.live() && panel.view().suppTarget == inv && panel.lay.at[iSupp] >= 0)
    {
        g.setColour (juce::Colours::black.withAlpha (juce::jmin (0.7f, grSm) * a));
        g.drawEllipse (p.x - rr - 3.0f, p.y - rr - 3.0f, (rr + 3.0f) * 2.0f, (rr + 3.0f) * 2.0f, 5.0f);
        const float cr = rr + 15.0f - 9.0f * grSm;
        g.setColour (look::kGold.withAlpha (0.5f * grSm * a));
        g.drawEllipse (p.x - cr, p.y - cr, cr * 2.0f, cr * 2.0f, 1.0f);
    }

    g.setColour (isSel ? look::kGoldHi.withAlpha (a) : col.withAlpha (a * (0.75f + 0.25f * f.lift)));
    g.drawEllipse (p.x - rr, p.y - rr, rr * 2.0f, rr * 2.0f, isSel ? 2.2f : 1.4f + 0.4f * f.lift);
    fx::drawGlyph (g, inv, p, rr * 0.5f, (isSel ? look::kGoldHi : col).brighter (0.6f * f.flash), a, std::sin (time * 0.35f + (float) inv) * 0.12f);

    // the two Omens
    const float o1r = rr + (k < kSlots ? 4.5f : 3.8f), o2r = rr + (k < kSlots ? 8.5f : 7.2f);
    g.setColour (look::kViolet.withAlpha (a * 0.16f));
    g.drawEllipse (p.x - o1r, p.y - o1r, o1r * 2.0f, o1r * 2.0f, 2.0f);
    sk::rite::arc (g, p, o1r, 0.0f, kTwoPi * juce::jlimit (0.01f, 1.0f, f.om[0]), look::kViolet.brighter (0.3f).withAlpha (a), 2.0f);
    g.setColour (look::kGold.withAlpha (a * 0.12f));
    g.drawEllipse (p.x - o2r, p.y - o2r, o2r * 2.0f, o2r * 2.0f, 1.5f);
    sk::rite::arc (g, p, o2r, 0.0f, kTwoPi * juce::jlimit (0.01f, 1.0f, f.om[1]), look::kGold.withAlpha (a * 0.95f), 1.5f);
    if (f.om[0] > 0.02f)
    {
        const auto tip = fx::polar (p, o1r, kTwoPi * f.om[0]);
        fx::soft (g, dot, tip.x, tip.y, 4.5f, look::kVioletHi.withAlpha (a * 0.7f));
    }
    if (f.flare > 0.02f)
    {
        const float fr = rr + 4.0f + (1.0f - f.flare) * 18.0f;
        g.setColour (col.brighter (0.5f).withAlpha (a * f.flare * 0.8f));
        g.drawEllipse (p.x - fr, p.y - fr, fr * 2.0f, fr * 2.0f, 1.4f);
    }
    if (inv == iSupp && grSm > 0.01f)
        sk::rite::arc (g, p, rr - 3.5f, -kTwoPi * juce::jmin (1.0f, grSm), 0.0f, look::kGold.withAlpha (a * 0.85f), 1.6f);

    // the selected one: rotating gold runes
    if (f.sel > 0.02f)
    {
        g.setColour (look::kGold.withAlpha (a * 0.8f * f.sel));
        g.fillPath (k < kSlots ? selRunesRing : selRunesLane, juce::AffineTransform::rotation (time * 0.5f).translated (p.x, p.y));
        const float sr = baseR + (k < kSlots ? 21.0f : 18.0f);
        g.setColour (look::kGoldHi.withAlpha (a * 0.25f * f.sel));
        g.drawEllipse (p.x - sr, p.y - sr, sr * 2.0f, sr * 2.0f, 0.8f);
    }
    // the place number while hovered
    if (f.lift > 0.05f)
    {
        g.setColour (look::kDim.withAlpha (f.lift * a));
        g.setFont (sk::rite::mono (9.0f));
        const auto lp = k < kSlots ? fx::polar (centre(), kR - baseR - 15.0f, fx::deg (placeDeg (k))) : juce::Point<float> (p.x, p.y - baseR - 15.0f);
        g.drawText (placeTag (k), juce::Rectangle<float> (lp.x - 14.0f, lp.y - 6.0f, 28.0f, 12.0f), juce::Justification::centred, false);
    }
}

void Ring::drawMarkers (juce::Graphics& g)
{
    const auto c = centre();
    const float lv[2] = { level, outLevel };
    const float dg[2] = { kInDeg, kInDeg + kArcDeg };
    const char* names[2] = { "IN", "OUT" };
    for (int i = 0; i < 2; ++i)
    {
        const auto q = fx::polar (c, kR, fx::deg (dg[i]));
        fx::soft (g, dot, q.x, q.y, 10.0f + 6.0f * lv[i], look::kGold.withAlpha (0.15f + 0.55f * lv[i]));
        const auto tr = juce::AffineTransform::rotation (0.0f).translated (q.x, q.y);
        g.setColour (look::kBg);
        g.fillPath (dia4, tr);
        g.setColour (look::kGold);
        g.strokePath (dia4, juce::PathStrokeType (1.3f), tr);
        label (g, names[i], fx::polar (c, kR + 16.0f, fx::deg (dg[i] + (i == 0 ? 3.0f : -3.0f))), look::kGold, 9.5f, 40.0f);
    }
}

void Ring::drawMiddle (juce::Graphics& g)
{
    const auto c = centre();
    const auto& L = panel.lay;
    const bool lv = panel.live();
    const float base = 1.0f - focusAmt;
    auto text = [&g] (const juce::String& s, float x, float y, float w, float h, juce::Font f, juce::Colour col)
    {
        g.setFont (f);
        g.setColour (col);
        g.drawText (s, juce::Rectangle<float> (x - w * 0.5f, y - h * 0.5f, w, h), juce::Justification::centred, false);
    };
    if (base > 0.01f)
    {
        text ("SEED " + juce::String (panel.seed()), c.x, c.y - 64.0f, 140.0f, 12.0f, sk::rite::mono (9.0f), look::kDim.withAlpha (0.75f * base));
        text ("RITUAL", c.x, c.y - 47.0f, 160.0f, 18.0f, sk::rite::cinzel (14.5f).withExtraKerningFactor (0.3f), look::kInk.withAlpha (0.92f * base));
        text (juce::String (L.nRing) + " OF " + juce::String (kSlots) + " PLACES", c.x, c.y - 29.0f, 160.0f, 12.0f, sk::rite::mono (9.5f), look::kDim.withAlpha (base));
        text (juce::String (L.nLane) + " OF 3 IN THE LANE", c.x, c.y - 17.0f, 160.0f, 12.0f, sk::rite::mono (9.5f), look::kDim.withAlpha (base));
    }
    if (focusAmt > 0.01f)
    {
        text (focusTitle.toUpperCase(), c.x, c.y - 46.0f, 190.0f, 18.0f, sk::rite::cinzel (13.5f).withExtraKerningFactor (0.12f), focusCol.withAlpha (focusAmt));
        g.setFont (body (12.0f));
        g.setColour (look::kInk.withAlpha (0.85f * focusAmt));
        g.drawFittedText (focusSub, juce::Rectangle<int> ((int) c.x - 82, (int) c.y - 36, 164, 30), juce::Justification::centredTop, 2, 0.85f);
    }
    // tempo and level
    const float bpm = lv ? panel.view().bpm : panel.proc.getParam (pBpm);
    juce::String lvl = "-- DB";
    if (lv) lvl = juce::String (juce::roundToInt (20.0f * std::log10 (juce::jmax (1.0e-4f, outLevel)))) + " DB";
    const bool playing = lv && panel.view().playing;
    text (juce::String (juce::roundToInt (bpm)) + " BPM  " + (playing ? "HOST" : "FREE") + "  " + lvl, c.x, c.y + 1.0f, 170.0f, 12.0f,
          sk::rite::mono (9.5f), (playing ? look::kGoldHi : juce::Colour (0xff8fd8cc)).withAlpha (0.85f));
    const float ph = lv ? fx::clamp01 (panel.view().beat) : lastBeat;
    for (int i = 0; i < 4; ++i)
    {
        const bool cur = (beatCount % 4) == i;
        const float x = c.x - 15.0f + (float) i * 10.0f, y = c.y + 14.0f;
        const float a = cur ? 0.35f + 0.65f * (1.0f - ph) * (1.0f - ph) : 0.22f;
        if (cur) fx::soft (g, dot, x, y, 6.0f, look::kGold.withAlpha (0.5f * a));
        g.setColour ((cur ? look::kGoldHi : look::kDim).withAlpha (a));
        g.fillEllipse (x - 1.8f, y - 1.8f, 3.6f, 3.6f);
    }
}

void Ring::paint (juce::Graphics& g)
{
    const float ps = g.getInternalContext().getPhysicalPixelScaleFactor();
    if (! staticLayer.isValid() || std::abs (ps - staticScale) > 0.02f) buildStatic (ps);
    const auto b = getLocalBounds().toFloat();
    const auto c = centre();
    if (aurora.image().isValid()) g.drawImage (aurora.image(), b);
    g.drawImage (staticLayer, b);
    dust.draw (g, dot, time * (sk::motion::on() ? 1.0f : 0.2f), parallax, level);
    drawGeometry (g);
    drawConduit (g);
    drawBindings (g);
    drawSigils (g);

    const auto& L = panel.lay;
    for (int k = 0; k < kPlaces; ++k)
        if (L.inv[k] < 0 || nfx[(size_t) L.inv[k]].birth < 0.0f) drawEmpty (g, k);
    for (const auto& gh : ghosts)
    {
        if (gh.t >= 1.0f || gh.inv < 0) continue;
        const float a = 1.0f - gh.t, r = gh.r * (1.0f + 0.5f * gh.t);
        const auto col = look::invColour (gh.inv);
        fx::soft (g, dot, gh.pos.x, gh.pos.y, r * 2.2f, col.withAlpha (0.3f * a));
        g.setColour (col.withAlpha (a));
        g.drawEllipse (gh.pos.x - r, gh.pos.y - r, r * 2.0f, r * 2.0f, 1.2f);
        fx::drawGlyph (g, gh.inv, gh.pos, r * 0.5f, col, a, gh.t * 1.5f);
    }
    int selK = -1;
    for (int k = 0; k < kPlaces; ++k)
    {
        const int inv = L.inv[k];
        if (inv < 0) continue;
        if (inv == panel.selInv) { selK = k; continue; }
        drawNode (g, k, inv, nfx[(size_t) inv].pos, dragging && k == dragFrom ? 0.3f : 1.0f);
    }
    if (selK >= 0) drawNode (g, selK, L.inv[selK], nfx[(size_t) L.inv[selK]].pos, dragging && selK == dragFrom ? 0.3f : 1.0f);
    if (dragging && dragFrom >= 0 && L.inv[dragFrom] >= 0)
    {
        const int t = placeAt (dragPos);
        if (t >= 0 && t != dragFrom)
        {
            const auto tp = placePos (t);
            g.setColour (look::kTeal);
            g.drawEllipse (tp.x - nodeR (t) - 4.0f, tp.y - nodeR (t) - 4.0f, (nodeR (t) + 4.0f) * 2.0f, (nodeR (t) + 4.0f) * 2.0f, 1.6f);
        }
        drawNode (g, dragFrom, L.inv[dragFrom], dragPos, 1.0f);
    }

    parts.draw (g, dot);
    for (const auto& w : waves)
    {
        if (w.t >= 1.0f) continue;
        const float e = fx::ease (w.t), r = w.r0 + w.grow * e;
        g.setColour (juce::Colour (w.argb).withAlpha ((1.0f - w.t) * 0.8f));
        g.drawEllipse (w.pos.x - r, w.pos.y - r, r * 2.0f, r * 2.0f, 0.6f + 2.4f * (1.0f - w.t));
    }
    drawMarkers (g);
    drawMiddle (g);
    if (ringFlash > 0.01f)
    {
        fx::soft (g, dot, c.x, c.y, kR * 1.5f, look::kGoldHi.withAlpha (0.18f * ringFlash));
        g.setColour (look::kGoldHi.withAlpha (ringFlash * 0.8f));
        g.drawEllipse (c.x - kR, c.y - kR, kR * 2.0f, kR * 2.0f, 1.0f + 3.0f * ringFlash);
    }
    if (panel.bypassed())
    {
        g.setColour (look::kBg.withAlpha (0.35f));
        g.fillRect (b);
    }
}

//------------------------------------------------------------------------------
void Ring::updateHover()
{
    hoverBind = bindAt (mouse);
    hoverSigil = hoverBind >= 0 ? -1 : sigilAt (mouse);
    hoverPlace = (hoverBind >= 0 || hoverSigil >= 0) ? -1 : placeAt (mouse);
    juce::String h;
    focusTitle = {}; focusSub = {};
    const auto& L = panel.lay;
    if (hoverBind >= 0)
    {
        const auto& d = kBindDefs[hoverBind];
        const bool on = panel.proc.getParam (pBind0 + hoverBind) > 0.5f;
        h = juce::String (d.name) + (on ? " (on, click to switch it off): " : " (off, click to switch it on): ") + d.text;
        focusTitle = d.name; focusSub = d.text; focusCol = on ? look::kGoldHi : look::kDim;
    }
    else if (hoverSigil >= 0)
    {
        juce::StringArray tg;
        for (int k = 0; k < 3; ++k)
        {
            const int t = (int) std::lround (panel.proc.getParam (sigTargetParam (hoverSigil, k)));
            if (t >= 1 && t <= kNumTargets) tg.add (kTargets[t]);
        }
        const auto drives = tg.isEmpty() ? juce::String ("drives nothing yet") : "drives " + tg.joinIntoString (", ");
        h = juce::String (kSigilNames[hoverSigil]) + " " + drives + ". Click to open the Sigils.";
        focusTitle = kSigilNames[hoverSigil]; focusSub = drives; focusCol = look::kVioletHi;
    }
    else if (hoverPlace >= 0)
    {
        const int inv = L.inv[hoverPlace];
        if (inv >= 0)
        {
            h = juce::String (kInvNames[inv]) + ", " + kInvFns[inv] + " (" + placeLong (hoverPlace) + (hoverPlace < kSlots ? ": on the ring, in series with the others" : ": in the parallel lane, beside the ring")
              + "). Click to open it, drag it to another place to swap, right-click to send it away.";
            focusTitle = kInvNames[inv]; focusSub = juce::String (kInvFns[inv]) + ", " + placeLong (hoverPlace); focusCol = look::invColour (inv);
        }
        else
            h = juce::String (hoverPlace < kSlots ? "An empty place on the ring (" : "An empty spot in the parallel lane (") + placeLong (hoverPlace)
              + (hoverPlace < kSlots ? "): the sound passes through the ring's places one after another. " : "): lane Invocations hear the dry input on their own and are added beside the ring. ")
              + "Click it, then choose from the Codex. Right-click to call one here.";
    }
    else
    {
        const auto c = centre();
        if (mouse.getDistanceFrom (fx::polar (c, kR, fx::deg (kInDeg))) < 12.0f) h = "IN: the sound enters here and travels clockwise through every Invocation.";
        else if (mouse.getDistanceFrom (fx::polar (c, kR, fx::deg (kInDeg + kArcDeg))) < 12.0f) h = "OUT: the Ritual and its parallel lane leave here for the master row.";
    }
    panel.hint = h;
    const bool clickable = hoverBind >= 0 || hoverSigil >= 0 || hoverPlace >= 0;
    setMouseCursor (clickable ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void Ring::mouseMove (const juce::MouseEvent& e)
{
    mouse = e.position;
    mouseIn = true;
    updateHover();
}

void Ring::mouseExit (const juce::MouseEvent&)
{
    mouseIn = false;
    hoverPlace = hoverBind = hoverSigil = -1;
    focusTitle = {};
    panel.hint = {};
}

void Ring::mouseDown (const juce::MouseEvent& e)
{
    mouse = e.position;
    dragFrom = -1; dragging = false;
    if (e.mods.isPopupMenu())
    {
        const int k = placeAt (e.position);
        if (k < 0) return;
        const int inv = panel.lay.inv[k];
        juce::PopupMenu m;
        if (inv >= 0)
        {
            m.addSectionHeader (kInvNames[inv]);
            m.addItem (1, "Send away");
        }
        else
        {
            m.addSectionHeader ("Call an Invocation to " + placeLong (k));
            for (int i = 0; i < kNumInv; ++i)
                if (panel.lay.at[i] < 0) m.addItem (100 + i, juce::String (kInvNames[i]) + "  (" + kInvFns[i] + ")");
        }
        juce::Component::SafePointer<Ring> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, k] (int r)
        {
            if (safe == nullptr) return;
            if (r == 1) safe->panel.sendAway (k);
            else if (r >= 100) { safe->panel.arm (k); safe->panel.codexPick (r - 100); }
        });
        return;
    }
    const int b = bindAt (e.position);
    if (b >= 0) { panel.toggleParam (pBind0 + b); updateHover(); return; }
    if (sigilAt (e.position) >= 0) { panel.openSigils(); return; }
    const int k = placeAt (e.position);
    if (k < 0) return;
    if (panel.lay.inv[k] >= 0)
    {
        panel.select (k);
        dragFrom = k;
        downPos = dragPos = e.position;
    }
    else panel.arm (k);
}

void Ring::mouseDrag (const juce::MouseEvent& e)
{
    if (dragFrom < 0) return;
    dragPos = e.position;
    if (dragPos.getDistanceFrom (downPos) > 5.0f) dragging = true;
}

void Ring::mouseUp (const juce::MouseEvent& e)
{
    if (dragging && dragFrom >= 0)
    {
        const int t = placeAt (e.position);
        if (t >= 0 && t != dragFrom) panel.swapPlaces (dragFrom, t);
    }
    dragFrom = -1;
    dragging = false;
}

//==============================================================================
// The drawer
Drawer::Drawer (RitualPanel& p) : panel (p)
{
    for (auto* b : { &moreBtn, &awayBtn, &purifyBtn }) addChildComponent (*b);
    moreBtn.setTooltip ("More of its controls.");
    awayBtn.setTooltip ("Send it away from the Ritual (or right-click it on the ring).");
    purifyBtn.setTooltip ("Heal Decay's rot at once.");
    moreBtn.onClick = [this] { more = ! more; place(); repaint(); };
    awayBtn.onClick = [this] { if (panel.selPlace >= 0) panel.sendAway (panel.selPlace); };
    purifyBtn.onClick = [this] { panel.proc.sendCommand (cmdPurify); purifyFlash = 1.0f; panel.ring.purifyFx(); };
}

void Drawer::build (int inv)
{
    auto add = [this] (std::vector<Ctl>& v, int param)
    {
        Ctl c;
        if (kParams[param].kind == 0)
        {
            auto n = std::make_unique<sk::rite::Node> (panel.proc, param, shortLabel (param));
            c.node = n.get();
            c.comp = std::move (n);
        }
        else
        {
            auto pk = std::make_unique<Pick> (panel.proc, param, shortLabel (param));
            c.pick = pk.get();
            c.comp = std::move (pk);
        }
        addChildComponent (*c.comp);
        v.push_back (std::move (c));
    };
    for (int i = 0; i < kControls[inv].n; ++i) add (mainCtl[(size_t) inv], kControls[inv].p[i]);
    for (int i = 0; i < kControls[inv].nx; ++i) add (moreCtl[(size_t) inv], kControls[inv].x[i]);
    built[(size_t) inv] = true;
}

void Drawer::place()
{
    const int inv = panel.selInv;
    if (inv >= 0 && ! built[(size_t) inv]) build (inv);
    if (inv != shownInv) more = false;
    shownInv = inv;
    shownMore = more;
    for (int i = 0; i < kNumInv; ++i)
    {
        for (auto& c : mainCtl[(size_t) i]) c.comp->setVisible (false);
        for (auto& c : moreCtl[(size_t) i]) c.comp->setVisible (false);
    }
    moreBtn.setVisible (false); awayBtn.setVisible (false); purifyBtn.setVisible (false);

    nRows = 0;
    if (inv >= 0)
        for (int b = 0; b < kBinds && nRows < (int) rows.size(); ++b)
            if (kBindDefs[b].from == inv || kBindDefs[b].to == inv) rows[(size_t) nRows++] = b;
    if (inv < 0) return;

    auto& list = more ? moreCtl[(size_t) inv] : mainCtl[(size_t) inv];
    const float cw = (float) (getWidth() - 14) / 3.0f;
    for (size_t i = 0; i < list.size(); ++i)
    {
        const int col = (int) i % 3, row = (int) i / 3;
        list[i].comp->setBounds (juce::roundToInt (7.0f + (float) col * cw), 100 + row * 82, juce::roundToInt (cw), 80);
        list[i].comp->setVisible (true);
    }
    int x = 10;
    const int y = 268;
    if (kControls[inv].nx > 0)
    {
        moreBtn.setButtonText (more ? "BACK" : "MORE");
        moreBtn.setBounds (x, y, 62, 24);
        moreBtn.setVisible (true);
        x += 66;
    }
    awayBtn.setBounds (x, y, 98, 24);
    awayBtn.setVisible (true);
    x += 102;
    if (inv == iCorr) { purifyBtn.setBounds (x, y, getWidth() - 10 - x, 24); purifyBtn.setVisible (true); }
}

void Drawer::frame (float dt)
{
    t += dt;
    if (panel.selInv != shownInv || more != shownMore) place();
    const int inv = panel.selInv;
    for (int k = 0; k < 2; ++k) om[k] = fx::approach (om[k], inv >= 0 ? panel.omen (inv, k) : 0.0f, 12.0f, dt);
    purifyFlash = fx::approach (purifyFlash, 0.0f, 2.5f, dt);
    if (inv >= 0)
        for (auto& c : (more ? moreCtl : mainCtl)[(size_t) inv])
        {
            if (c.node != nullptr) c.node->lit = om[0];
            if (c.pick != nullptr) c.pick->lit = om[0];
        }
    if ((++frameNo & 1) == 0) repaint();
}

int Drawer::bindRowAt (juce::Point<float> p) const
{
    const float rh = nRows > 5 ? 16.0f : 18.0f;
    if (panel.selInv < 0 || p.y < bindTop() || p.x < 8.0f) return -1;
    const int i = (int) ((p.y - bindTop()) / rh);
    return i < nRows ? i : -1;
}

void Drawer::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    const float w = (float) getWidth();
    const int inv = panel.selInv;
    const auto col = inv >= 0 ? look::invColour (inv) : look::kGold;
    g.setColour (look::kPanel.withAlpha (0.92f));
    g.fillRoundedRectangle (b, 5.0f);
    {
        juce::ColourGradient gr (col.withAlpha (0.11f + 0.06f * om[0]), b.getX(), b.getY(), col.withAlpha (0.0f), b.getX(), b.getY() + 130.0f, false);
        g.setGradientFill (gr);
        g.fillRoundedRectangle (b.withHeight (130.0f), 5.0f);
    }
    g.setColour (P.line);
    g.drawRoundedRectangle (b, 5.0f, 1.0f);

    if (inv < 0)
    {
        const bool empty = panel.selPlace >= 0;
        g.setColour (P.accent);
        g.setFont (sk::rite::cinzel (16.0f).withExtraKerningFactor (0.08f));
        g.drawText (empty ? "AN EMPTY PLACE" : "THE RITUAL", juce::Rectangle<float> (14.0f, 16.0f, w - 28.0f, 22.0f), juce::Justification::centredLeft, false);
        if (empty)
        {
            g.setColour (P.dim);
            g.setFont (sk::rite::mono (9.5f, 0.14f));
            g.drawText (placeLong (panel.selPlace).toUpperCase() + (panel.selPlace < kSlots ? " ON THE RING" : ""), juce::Rectangle<float> (14.0f, 40.0f, w - 28.0f, 12.0f), juce::Justification::centredLeft, false);
        }
        g.setColour (P.ink.withAlpha (0.9f));
        g.setFont (body (13.0f));
        const juce::String txt = empty
            ? (panel.pending == panel.selPlace ? juce::String ("Armed. The next Invocation you choose in the Codex will stand here.")
                                               : juce::String ("Choose an Invocation from the Codex and it will stand here, or in the first free place."))
            : juce::String ("Sound enters at IN and travels clockwise through every Invocation to OUT. The parallel lane hears the input on its own and is summed in at the end.");
        g.drawFittedText (txt, juce::Rectangle<int> (14, 60, (int) w - 28, 70), juce::Justification::topLeft, 5, 0.9f);
        section (g, "THE FOUR DISCIPLINES", 146.0f, w);
        for (int d = 0; d < 4; ++d)
        {
            int placed = 0, total = 0;
            for (int i = 0; i < kNumInv; ++i) if (look::disciplineOf (i) == d) { ++total; if (panel.lay.at[i] >= 0) ++placed; }
            const float y = 168.0f + (float) d * 24.0f;
            const auto dc = look::disciplineColour (d);
            g.setColour (dc);
            g.fillPath (fx::diamond (4.0f), juce::AffineTransform::translation (20.0f, y + 8.0f));
            g.setFont (sk::rite::cinzel (11.0f).withExtraKerningFactor (0.18f));
            g.drawText (juce::String (kDisciplines[d]).toUpperCase(), juce::Rectangle<float> (32.0f, y, 120.0f, 16.0f), juce::Justification::centredLeft, false);
            g.setColour (P.dim);
            g.setFont (sk::rite::mono (9.5f));
            g.drawText (juce::String (placed) + " / " + juce::String (total), juce::Rectangle<float> (w - 70.0f, y, 56.0f, 16.0f), juce::Justification::centredRight, false);
        }
        section (g, "HOW IT WORKS", 272.0f, w);
        g.setColour (P.ink.withAlpha (0.8f));
        g.setFont (body (12.5f));
        g.drawFittedText ("Nineteen Invocations, each standing once: eight places on the ring, three in the lane. Click one to open it here; drag it to swap places; right-click to send it away. "
                          "Violet threads are Bindings: click a diamond to switch one. The orbs on the outer ring are the Sigils; ROLL divines a new Ritual from the seed.",
                          juce::Rectangle<int> (14, 292, (int) w - 28, 190), juce::Justification::topLeft, 12, 0.9f);
        return;
    }

    // header
    const juce::Point<float> gc (30.0f, 32.0f);
    sk::rite::glow (g, gc, 30.0f, col, 0.16f + 0.25f * om[0] + 0.4f * purifyFlash);
    fx::drawGlyph (g, inv, gc, 16.0f, col, 1.0f, std::sin (t * 0.4f) * 0.1f);
    g.setColour (col);
    g.setFont (sk::rite::mono (9.5f, 0.12f));
    g.drawText (juce::String (kDisciplines[look::disciplineOf (inv)]).toUpperCase() + "  .  " + juce::String (kInvFns[inv]).toUpperCase(),
                juce::Rectangle<float> (56.0f, 12.0f, w - 64.0f, 12.0f), juce::Justification::centredLeft, false);
    g.setColour (P.accent);
    g.setFont (sk::rite::cinzel (17.0f).withExtraKerningFactor (0.06f));
    g.drawFittedText (juce::String (kInvNames[inv]).toUpperCase(), juce::Rectangle<int> (56, 24, (int) w - 56 - 40, 24), juce::Justification::centredLeft, 1, 0.6f);
    if (panel.selPlace >= 0)
    {
        g.setColour (P.dim);
        g.setFont (sk::rite::mono (10.0f));
        g.drawText (placeTag (panel.selPlace), juce::Rectangle<float> (w - 42.0f, 28.0f, 32.0f, 16.0f), juce::Justification::centredRight, false);
    }
    g.setColour (P.ink.withAlpha (0.88f));
    g.setFont (body (12.5f));
    g.drawFittedText (kLore[inv], juce::Rectangle<int> (12, 54, (int) w - 24, 44), juce::Justification::topLeft, 3, 0.9f);

    // Omens
    section (g, "OMENS", 298.0f, w);
    for (int k = 0; k < 2; ++k)
    {
        const float y = 314.0f + (float) k * 16.0f;
        const auto oc = k == 0 ? look::kViolet : look::kGold;
        g.setColour (P.ink.withAlpha (0.85f));
        g.setFont (body (12.0f));
        g.drawText (kOmenNames[inv][k], juce::Rectangle<float> (12.0f, y, 72.0f, 14.0f), juce::Justification::centredLeft, true);
        const juce::Rectangle<float> tr (86.0f, y + 5.0f, w - 86.0f - 40.0f, 5.0f);
        g.setColour (juce::Colour (0xff1a1426));
        g.fillRect (tr);
        const float fw = tr.getWidth() * fx::clamp01 (om[k]);
        if (fw > 0.5f)
        {
            g.setGradientFill (juce::ColourGradient (oc.darker (0.8f), tr.getX(), 0.0f, oc.brighter (0.2f), tr.getX() + fw, 0.0f, false));
            g.fillRect (tr.withWidth (fw));
            sk::rite::glow (g, { tr.getX() + fw, tr.getCentreY() }, 7.0f, oc, 0.6f);
        }
        g.setColour (P.dim);
        g.setFont (sk::rite::mono (9.5f));
        g.drawText (juce::String (juce::roundToInt (om[k] * 100.0f)), juce::Rectangle<float> (w - 38.0f, y, 26.0f, 14.0f), juce::Justification::centredRight, false);
    }

    // Bindings
    section (g, "BINDINGS", 348.0f, w);
    const float rh = nRows > 5 ? 16.0f : 18.0f;
    for (int i = 0; i < nRows; ++i)
    {
        const int bi = rows[(size_t) i];
        const auto& d = kBindDefs[bi];
        const int other = d.from == inv ? d.to : d.from;
        const bool present = panel.lay.at[other] >= 0, on = panel.proc.getParam (pBind0 + bi) > 0.5f;
        const float y = bindTop() + (float) i * rh;
        if (hoverRow == i) { g.setColour (juce::Colours::white.withAlpha (0.04f)); g.fillRect (6.0f, y, w - 12.0f, rh); }
        const juce::Rectangle<float> sw (12.0f, y + (rh - 12.0f) * 0.5f, 26.0f, 12.0f);
        const float al = present ? 1.0f : 0.45f;
        g.setColour (P.bg);
        g.fillRoundedRectangle (sw, 6.0f);
        g.setColour ((on ? P.accent : P.line.brighter (0.3f)).withAlpha (al));
        g.drawRoundedRectangle (sw, 6.0f, 1.1f);
        const float kx = on ? sw.getRight() - 6.0f : sw.getX() + 6.0f;
        if (on && present) sk::rite::glow (g, { kx, sw.getCentreY() }, 9.0f, P.accent, 0.5f);
        g.setColour ((on ? P.accent : P.dim).withAlpha (al));
        g.fillEllipse (kx - 4.0f, sw.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (present ? (on ? P.accent : P.ink.withAlpha (0.7f)) : P.dim.withAlpha (0.5f));
        g.setFont (sk::rite::cinzel (10.0f).withExtraKerningFactor (0.04f));
        g.drawFittedText (juce::String (d.name).toUpperCase(), juce::Rectangle<int> (44, (int) y, (int) w - 54, (int) rh), juce::Justification::centredLeft, 1, 0.7f);
    }
    float y = bindTop();
    if (nRows == 0)
    {
        g.setColour (P.dim);
        g.setFont (body (12.0f));
        g.drawFittedText ("No Binding of its own. It still publishes its Omens to the Sigils and its neighbours.", juce::Rectangle<int> (12, (int) y, (int) w - 24, 32), juce::Justification::topLeft, 2, 0.9f);
        y += 36.0f;
    }
    else y += (float) nRows * rh + 6.0f;

    // Sigils reaching in
    juce::StringArray sg;
    for (int s = 0; s < kSigils; ++s)
        for (int k = 0; k < 3; ++k)
        {
            const int tv = (int) std::lround (panel.proc.getParam (sigTargetParam (s, k)));
            if (tv >= 1 && tv <= kNumTargets && targetInv (tv - 1) == inv) { sg.addIfNotAlreadyThere (kSigilNames[s]); break; }
        }
    y = juce::jmin (y, 462.0f);
    section (g, "SIGILS REACHING IN", y, w);
    g.setColour (sg.isEmpty() ? P.dim : look::kVioletHi);
    g.setFont (body (12.0f));
    g.drawFittedText (sg.isEmpty() ? juce::String ("None yet: choose one on the SIGILS tab.") : sg.joinIntoString (", "),
                      juce::Rectangle<int> (12, (int) y + 15, (int) w - 24, 18), juce::Justification::centredLeft, 1, 0.8f);
}

void Drawer::mouseMove (const juce::MouseEvent& e)
{
    const int r = bindRowAt (e.position);
    if (r != hoverRow) { hoverRow = r; repaint(); }
    setMouseCursor (r >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    if (r < 0) { panel.hint = {}; return; }
    const auto& d = kBindDefs[rows[(size_t) r]];
    const int other = d.from == panel.selInv ? d.to : d.from;
    panel.hint = juce::String (d.name) + ": " + d.text + (panel.lay.at[other] >= 0 ? juce::String() : " (" + juce::String (kInvNames[other]) + " is not in the Ritual, so it waits.)");
}

void Drawer::mouseExit (const juce::MouseEvent&) { hoverRow = -1; panel.hint = {}; repaint(); }

void Drawer::mouseDown (const juce::MouseEvent& e)
{
    const int r = bindRowAt (e.position);
    if (r >= 0) { panel.toggleParam (pBind0 + rows[(size_t) r]); repaint(); }
}

//==============================================================================
RitualPanel::RitualPanel (ConfluxProcessor& p, ConfluxEditor& e)
    : proc (p), editor (e), codex (*this), ring (*this), drawer (*this)
{
    lay.read (proc);
    for (int k = 0; k < kPlaces; ++k)
        if (lay.inv[k] >= 0) { selPlace = k; selInv = lay.inv[k]; break; }
    addAndMakeVisible (ring);
    addAndMakeVisible (codex);
    addAndMakeVisible (drawer);
}

void RitualPanel::resized()
{
    codex.setBounds (0, 0, 188, 500);
    ring.setBounds (196, 0, 404, 500);
    drawer.setBounds (604, 0, 236, 500);
}

const View& RitualPanel::view() const { return editor.getView(); }
bool RitualPanel::live() const { return editor.isLive(); }
bool RitualPanel::bypassed() const { return editor.isBypassed(); }
juce::uint32 RitualPanel::seed() const { return editor.getSeed(); }

float RitualPanel::omen (int inv, int k) const
{
    if (! live() || inv < 0) return 0.0f;
    const auto& v = view();
    for (int j = 0; j < kSlots; ++j)
    {
        if (v.slot[j] < 0) break;
        if (v.slot[j] == inv) return fx::clamp01 (v.omen[j][k]);
    }
    for (int j = 0; j < kLanes; ++j)
        if (v.lane[j] == inv) return fx::clamp01 (v.laneOmen[j][k]);
    return 0.0f;
}

void RitualPanel::frame (float dt)
{
    lay.read (proc);
    rolling = juce::jmax (0.0f, rolling - dt);
    if (pending >= 0 && lay.inv[pending] >= 0) pending = -1;
    if (selInv >= 0) { if (lay.at[selInv] >= 0) selPlace = lay.at[selInv]; else selInv = -1; }
    else if (selPlace >= 0 && lay.inv[selPlace] >= 0) selInv = lay.inv[selPlace];
    ring.frame (dt);
    codex.frame (dt);
    drawer.frame (dt);
}

void RitualPanel::setParams (const int* idx, const float* val, int n)
{
    juce::RangedAudioParameter* ps[32] {};
    n = juce::jmin (n, 32);
    for (int i = 0; i < n; ++i)
        if ((ps[i] = proc.state->getParameter (proc.info (idx[i]).id)) != nullptr) ps[i]->beginChangeGesture();
    for (int i = 0; i < n; ++i)
        if (ps[i] != nullptr)
        {
            const auto& in = proc.info (idx[i]);
            ps[i]->setValueNotifyingHost (ps[i]->convertTo0to1 (juce::jlimit (in.lo, in.hi, val[i])));
        }
    for (int i = 0; i < n; ++i)
        if (ps[i] != nullptr) ps[i]->endChangeGesture();
    lay.read (proc);
}

void RitualPanel::select (int place)
{
    selPlace = place;
    selInv = lay.inv[place];
    pending = -1;
}

void RitualPanel::arm (int place)
{
    pending = place;
    selPlace = place;
    selInv = -1;
    hint = "Armed: choose an Invocation from the Codex and it will stand at " + placeLong (place) + ".";
}

int RitualPanel::nextTarget() const
{
    if (pending >= 0 && lay.inv[pending] < 0) return pending;
    for (int k = 0; k < kPlaces; ++k) if (lay.inv[k] < 0) return k;
    return -1;
}

void RitualPanel::codexPick (int inv)
{
    if (inv < 0 || inv >= kNumInv) return;
    if (lay.at[inv] >= 0) { select (lay.at[inv]); return; }
    const int target = nextTarget();
    if (target < 0) { hint = "The ring and the lane are full. Send one away first (right-click it on the ring)."; return; }
    int idx[kPlaces]; float val[kPlaces]; int n = 0;
    idx[n] = placeParam (target); val[n++] = (float) (inv + 1);
    for (int k = 0; k < kPlaces; ++k)
        if (k != target && lay.raw[k] == inv + 1) { idx[n] = placeParam (k); val[n++] = 0.0f; }   // no hidden duplicates
    setParams (idx, val, n);
    selInv = inv; selPlace = target; pending = -1;
}

void RitualPanel::sendAway (int place)
{
    if (place < 0 || place >= kPlaces) return;
    const int inv = lay.inv[place];
    if (inv < 0) return;
    int idx[kPlaces]; float val[kPlaces]; int n = 0;
    for (int k = 0; k < kPlaces; ++k)
        if (lay.raw[k] == inv + 1) { idx[n] = placeParam (k); val[n++] = 0.0f; }   // a hidden duplicate must not step in
    setParams (idx, val, n);
    if (selInv == inv) { selInv = -1; selPlace = place; }
}

void RitualPanel::swapPlaces (int a, int b)
{
    if (a == b || a < 0 || b < 0) return;
    const int ia = lay.inv[a], ib = lay.inv[b];
    if (ia < 0 && ib < 0) return;
    int idx[kPlaces]; float val[kPlaces]; int n = 0;
    idx[n] = placeParam (a); val[n++] = (float) (ib + 1);
    idx[n] = placeParam (b); val[n++] = (float) (ia + 1);
    for (int k = 0; k < kPlaces; ++k)
        if (k != a && k != b && ((ia >= 0 && lay.raw[k] == ia + 1) || (ib >= 0 && lay.raw[k] == ib + 1))) { idx[n] = placeParam (k); val[n++] = 0.0f; }
    setParams (idx, val, n);
    if (ia >= 0) { selInv = ia; selPlace = b; }
}

void RitualPanel::toggleParam (int param)
{
    const float v = proc.getParam (param) > 0.5f ? 0.0f : 1.0f;
    setParams (&param, &v, 1);
}

void RitualPanel::openSigils() { editor.showTab (1); }

void RitualPanel::onRoll()
{
    rolling = 0.8f;
    lay.read (proc);
    ring.rollFx();
}

//==============================================================================
ConfluxEditor::ConfluxEditor (ConfluxProcessor& p) : proc (p), tips (this, 600), chip (p)
{
    setLookAndFeel (&lnf);
    tips.setLookAndFeel (&lnf);
    ritual = std::make_unique<RitualPanel> (p, *this);
    others[0] = makeSigilsPanel (p);
    others[1] = makePerformPanel (p);
    others[2] = makeGrimoirePanel (p);
    others[3] = makeMasterPanel (p);
    tabs[0] = ritual.get();
    for (int i = 0; i < 4; ++i) tabs[(size_t) i + 1] = others[(size_t) i].get();
    for (auto* t2 : tabs)
        if (t2 != nullptr) { addChildComponent (*t2); t2->setBounds (kContent); }
    tabs[0]->setVisible (true);

    addAndMakeVisible (chip);
    addAndMakeVisible (rollBtn);
    addAndMakeVisible (seedBox);
    rollBtn.setTooltip ("Divination: build a new Ritual from the seed (one undo step). Each roll moves on to the next seed.");
    rollBtn.onClick = [this] { roll(); };

    if (proc.state != nullptr)
    {
        const auto v = proc.state->state.getProperty ("divSeed");
        if (! v.isVoid()) seed = (juce::uint32) juce::jlimit ((juce::int64) 1, (juce::int64) 999999999, (juce::int64) v);
    }
    const auto& P = sk::rite::pal();
    seedBox.setInputRestrictions (9, "0123456789");
    seedBox.setFont (sk::rite::mono (12.0f, 0.0f));
    seedBox.setJustification (juce::Justification::centred);
    seedBox.setColour (juce::TextEditor::backgroundColourId, look::kPanel);
    seedBox.setColour (juce::TextEditor::textColourId, P.ink);
    seedBox.setColour (juce::TextEditor::outlineColourId, P.line);
    seedBox.setColour (juce::TextEditor::focusedOutlineColourId, P.accent);
    seedBox.setColour (juce::CaretComponent::caretColourId, P.accent);
    seedBox.setTooltip ("The Divination seed. The same seed always builds the same Ritual.");
    seedBox.setText (juce::String (seed), false);
    seedBox.onReturnKey = [this] { commitSeed(); unfocusAllComponents(); };
    seedBox.onFocusLost = [this] { commitSeed(); };
    seedBox.onEscapeKey = [this] { seedBox.setText (juce::String (seed), false); unfocusAllComponents(); };

    setSize (kW, kH);
    lastMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (40);
}

ConfluxEditor::~ConfluxEditor()
{
    stopTimer();
    tips.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void ConfluxEditor::resized()
{
    chip.setBounds (588, 18, 160, 30);
    rollBtn.setBounds (754, 18, 52, 30);
    seedBox.setBounds (810, 19, 50, 28);
}

bool ConfluxEditor::isBypassed() const
{
    if (auto* b = proc.getBypassParameter()) return b->getValue() >= 0.5f;
    return false;
}

int ConfluxEditor::tabAt (juce::Point<float> p) const
{
    if (p.y < 12.0f || p.y > 56.0f) return -1;
    for (int i = 0; i < 5; ++i)
        if (p.x >= tabX (i) && p.x < tabX (i) + 78.0f) return i;
    return -1;
}

void ConfluxEditor::mouseMove (const juce::MouseEvent& e)
{
    const int h = tabAt (e.position);
    if (h != hoverTab) { hoverTab = h; repaint (0, 0, 590, 66); }
    if (h >= 0) setMouseCursor (juce::MouseCursor::PointingHandCursor);
    else setMouseCursor (juce::MouseCursor::NormalCursor);
}

void ConfluxEditor::mouseExit (const juce::MouseEvent&) { hoverTab = -1; repaint (0, 0, 590, 66); }

void ConfluxEditor::mouseDown (const juce::MouseEvent& e)
{
    const int h = tabAt (e.position);
    if (h >= 0) showTab (h);
}

void ConfluxEditor::showTab (int i)
{
    if (i < 0 || i > 4 || i == tab || tabs[(size_t) i] == nullptr) return;
    if (prevTab >= 0 && tabs[(size_t) prevTab] != nullptr)
    {
        auto* o = tabs[(size_t) prevTab];
        o->setVisible (false); o->setAlpha (1.0f); o->setTransform ({});
    }
    prevTab = tab;
    tab = i;
    transDir = tab > prevTab ? 1 : -1;
    trans = 0.0f;
    tabs[(size_t) tab]->setAlpha (0.0f);
    tabs[(size_t) tab]->setVisible (true);
    if (ritual != nullptr) ritual->hint = {};
    repaint();
}

void ConfluxEditor::commitSeed()
{
    const auto v = seedBox.getText().trim().getLargeIntValue();
    if (v >= 1) seed = (juce::uint32) juce::jlimit ((juce::int64) 1, (juce::int64) 999999999, v);
    seedBox.setText (juce::String (seed), false);
    if (proc.state != nullptr) proc.state->state.setProperty ("divSeed", (juce::int64) seed, nullptr);
}

void ConfluxEditor::roll()
{
    commitSeed();
    std::vector<float> cur ((size_t) kNumParams), out ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) cur[(size_t) i] = proc.getParam (i);
    cfx::divine (seed, cur.data(), out.data());
    std::vector<std::pair<juce::RangedAudioParameter*, float>> ch;
    for (int i = 0; i < kNumParams; ++i)
    {
        const float o = out[(size_t) i];
        if (! std::isfinite (o) || std::abs (o - cur[(size_t) i]) < 1.0e-6f) continue;
        if (auto* rp = proc.state->getParameter (proc.info (i).id))
            ch.push_back ({ rp, juce::jlimit (proc.info (i).lo, proc.info (i).hi, o) });
    }
    for (auto& c : ch) c.first->beginChangeGesture();       // one gesture group: one undo step in the host
    for (auto& c : ch) c.first->setValueNotifyingHost (c.first->convertTo0to1 (c.second));
    for (auto& c : ch) c.first->endChangeGesture();
    seed = seed >= 999999999u ? 1u : seed + 1u;
    seedBox.setText (juce::String (seed), false);
    if (proc.state != nullptr) proc.state->state.setProperty ("divSeed", (juce::int64) seed, nullptr);
    ritual->onRoll();   // (stays on the page you are on)
}

juce::String ConfluxEditor::statusLine() const
{
    auto pct = [] (float v) { return juce::String (juce::roundToInt (fx::clamp01 (v) * 100.0f)) + "%"; };
    if (tab == 0 && ritual != nullptr)
    {
        if (ritual->hint.isNotEmpty()) return ritual->hint;
        if (ritual->selInv >= 0)
        {
            const int inv = ritual->selInv;
            const bool inLane = ritual->selPlace >= kSlots;
            // what it is, where it stands (a place on the ring vs the lane), and its two live Omens
            return juce::String (kInvNames[inv]) + " (" + kInvFns[inv] + ") " + (inLane
                       ? "stands in lane " + juce::String (ritual->selPlace - kSlots + 1) + ": it hears the dry input on its own, beside the ring, and is added at Lane Level."
                       : "stands at place " + juce::String (ritual->selPlace + 1) + " on the ring: the sound passes through it in order.")
                 + "  Omens (live): " + kOmenNames[inv][0] + " " + pct (ritual->omen (inv, 0)) + ", " + kOmenNames[inv][1] + " " + pct (ritual->omen (inv, 1)) + ".";
        }
        if (ritual->pending >= 0) return "Armed: choose an Invocation from the Codex to place it at " + placeLong (ritual->pending) + ".";
        return juce::String (ritual->lay.nRing) + " of " + juce::String (kSlots) + " places and " + juce::String (ritual->lay.nLane) + " of " + juce::String (kLanes)
             + " lane spots used. Places are on the ring (in series, clockwise); lanes run beside it (in parallel). Click an Invocation to open it, or an empty spot to fill it.";
    }
    if (tab == 1)
    {
        juce::String v;
        for (int i = 0; i < kSigils; ++i) v += juce::String (kSigilNames[i]) + " " + pct (view.sig[i]) + (i + 1 < kSigils ? "  " : "");
        return "Sigils move controls by themselves. Now: " + v;
    }
    if (tab == 2)
        return "Macros: " + juce::String (kMacroNames[0]) + " " + pct (view.macro[0]) + ", " + kMacroNames[1] + " " + pct (view.macro[1]) + ", " + kMacroNames[2] + " "
             + pct (view.macro[2]) + ", " + kMacroNames[3] + " " + pct (view.macro[3]) + ".  Pad X " + pct (view.padX) + ", Y " + pct (view.padY)
             + ". Each macro and the pad move the controls you assign to them (hover a dial to see what it does).";
    if (tab == 3)
        return juce::String ("Every Manifestation (factory and yours). Click one to load it; the star keeps it among your favourites.");
    return "The master row after the ring: EQ, pan, width, then Mix, Output and the Ceiling (a limiter). Level now "
         + pct (view.outLevel) + ", tempo " + juce::String (juce::roundToInt (view.bpm)) + " BPM" + (view.playing ? " (host playing)." : ".");
}

void ConfluxEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = juce::jlimit (0.001f, 0.1f, (float) ((now - lastMs) * 0.001));
    lastMs = now;
    t += dt;
    ++frameNo;

    if (proc.copyView (view))
    {
        if (! haveView || view.ticks != lastTicks) { staleTime = 0.0f; lastTicks = view.ticks; }
        else staleTime += dt;
        haveView = true;
    }
    else staleTime += dt;
    level = fx::approach (level, isLive() ? fx::clamp01 (view.outLevel) : 0.0f, 8.0f, dt);

    // tab transition: slide and cross-fade
    if (trans < 1.0f)
    {
        trans = juce::jmin (1.0f, trans + dt / 0.32f);
        const float e = fx::ease (trans);
        if (auto* in = tabs[(size_t) tab])
        {
            in->setAlpha (e);
            in->setTransform (juce::AffineTransform::translation ((float) transDir * 26.0f * (1.0f - e), 0.0f));
        }
        if (prevTab >= 0)
            if (auto* o = tabs[(size_t) prevTab])
            {
                o->setAlpha (1.0f - e);
                o->setTransform (juce::AffineTransform::translation ((float) -transDir * 26.0f * e, 0.0f));
            }
        if (trans >= 1.0f)
        {
            if (prevTab >= 0 && tabs[(size_t) prevTab] != nullptr)
            {
                auto* o = tabs[(size_t) prevTab];
                o->setVisible (false); o->setAlpha (1.0f); o->setTransform ({});
            }
            if (auto* in = tabs[(size_t) tab]) { in->setAlpha (1.0f); in->setTransform ({}); }
            prevTab = -1;
        }
    }

    if (tab == 0 || prevTab == 0) ritual->frame (dt);
    otherTick += dt;
    if (otherTick >= 1.0f / 30.0f)
    {
        otherTick = 0.0f;
        for (int i = 1; i < 5; ++i)
            if (tabs[(size_t) i] != nullptr && tabs[(size_t) i]->isVisible()) tabs[(size_t) i]->tick();
    }

    // header: the underline slides, the mark breathes
    const float tx = tabX (tab);
    const bool moving = std::abs (ulX - tx) > 0.3f;
    ulX = fx::approach (ulX, tx, 14.0f, dt);
    ulW = fx::approach (ulW, 78.0f, 14.0f, dt);
    if (moving || (frameNo & 1) == 0) repaint (0, 0, 590, 66);

    if ((frameNo % 4) == 0)
    {
        const auto st = statusLine();
        const int idx = proc.getPresetIndex();
        const auto left = juce::String (isBypassed() ? "1" : "0") + (juce::isPositiveAndBelow (idx, proc.numPresets()) ? proc.presetName (idx) : juce::String ("Custom")) + (proc.presetIsEdited() ? "*" : "");
        if (st != lastStatus || left != lastLeft) { lastStatus = st; lastLeft = left; repaint (0, 580, kW, 40); }
    }
    if ((frameNo % 6) == 0) chip.repaint();
}

void ConfluxEditor::buildBackground (float scale)
{
    bgScale = scale;
    bg = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt ((float) kW * scale)), juce::jmax (1, juce::roundToInt ((float) kH * scale)), true);
    juce::Graphics g (bg);
    g.addTransform (juce::AffineTransform::scale (scale));
    g.fillAll (look::kBg);
    auto radial = [&g] (juce::Colour c, float x, float y, float r)
    {
        g.setGradientFill (juce::ColourGradient (c, x, y, c.withAlpha (0.0f), x + r, y, true));
        g.fillRect (0, 0, kW, kH);
    };
    radial (juce::Colour (0xff122020).withAlpha (0.8f), (float) kW * 0.5f, 0.0f, 340.0f);
    radial (juce::Colour (0xff1d1035).withAlpha (0.55f), (float) kW * 0.92f, (float) kH, 420.0f);
    radial (juce::Colour (0xff0f2a28).withAlpha (0.35f), 418.0f, 322.0f, 320.0f);
    g.setColour (look::kBg.withAlpha (0.5f));
    g.fillRect (0, 0, kW, 64);
    g.fillRect (0, 580, kW, 40);
    {
        juce::ColourGradient line (look::kGold.withAlpha (0.0f), 20.0f, 0.0f, look::kGold.withAlpha (0.0f), (float) kW - 20.0f, 0.0f, false);
        line.addColour (0.5, look::kGold.withAlpha (0.4f));
        g.setGradientFill (line);
        g.fillRect (20.0f, 64.0f, (float) kW - 40.0f, 1.0f);
    }
    g.setColour (look::kLine);
    g.fillRect (20, 582, kW - 40, 1);
    // gold brackets at the corners of the content area
    g.setColour (look::kGold.withAlpha (0.3f));
    const auto r = kContent.toFloat().expanded (6.0f);
    const float L = 12.0f;
    for (int i = 0; i < 4; ++i)
    {
        const float x = (i & 1) ? r.getRight() : r.getX(), y = (i & 2) ? r.getBottom() : r.getY();
        const float dx = (i & 1) ? -L : L, dy = (i & 2) ? -L : L;
        g.drawLine (x, y, x + dx, y, 1.0f);
        g.drawLine (x, y, x, y + dy, 1.0f);
        g.fillRect (x + dx * 0.33f - 1.5f, y + dy * 0.33f - 1.5f, 3.0f, 3.0f);   // the family's corner dot
    }
    g.setColour (look::kLine.withAlpha (0.8f));
    g.drawRect (0, 0, kW, kH, 1);
}

void ConfluxEditor::paint (juce::Graphics& g)
{
    const float ps = g.getInternalContext().getPhysicalPixelScaleFactor();
    if (! bg.isValid() || std::abs (ps - bgScale) > 0.02f) buildBackground (ps);
    g.drawImage (bg, juce::Rectangle<float> (0.0f, 0.0f, (float) kW, (float) kH));
    const auto& P = sk::rite::pal();

    // the mark: a ring broken at the top with a diamond in the gap, ticks turning round it
    const juce::Point<float> mc (36.0f, 34.0f);
    sk::rite::glow (g, mc, 26.0f, look::kGold, 0.10f + 0.3f * level);
    sk::rite::tickRing (g, mc, 15.0f, 24, 2.0f, look::kGold.withAlpha (0.45f), t * 0.15f, 6, 0.8f);
    {
        juce::Path p;
        p.addCentredArc (mc.x, mc.y, 11.0f, 11.0f, 0.0f, 0.4f, kTwoPi - 0.4f, true);
        g.setColour (look::kGold);
        g.strokePath (p, juce::PathStrokeType (1.4f));
    }
    g.setColour (look::kGoldHi);
    g.fillPath (fx::diamond (3.0f), juce::AffineTransform::translation (mc.x, mc.y - 11.0f));
    const float cr = 1.5f + 1.5f * level + 0.4f * std::sin (t * 2.0f);
    g.fillEllipse (mc.x - cr, mc.y - cr, cr * 2.0f, cr * 2.0f);
    brand::mark (brand::logo, { 18.0f, 16.0f, 36.0f, 36.0f });

    g.setColour (P.dim);
    g.setFont (sk::rite::cinzel (8.5f).withExtraKerningFactor (0.3f));
    g.drawText ("AUDIO SUMMONER", juce::Rectangle<float> (60.0f, 13.0f, 130.0f, 11.0f), juce::Justification::centredLeft, false);
    brand::mark (brand::name, { 60.0f, 12.0f, 110.0f, 13.0f });
    g.setFont (sk::rite::cinzel (19.0f).withExtraKerningFactor (0.16f));   // (fits between the mark and the tabs, which start at x = 190)
    g.setColour (look::kGold);
    g.drawText ("CONFLUX", juce::Rectangle<float> (59.0f, 25.0f, 132.0f, 26.0f), juce::Justification::centredLeft, false);
    g.setColour (look::kGoldHi.withAlpha (0.18f + 0.14f * std::sin (t * 0.8f)));
    g.drawText ("CONFLUX", juce::Rectangle<float> (59.0f, 25.0f, 132.0f, 26.0f), juce::Justification::centredLeft, false);

    // tabs and the sliding underline
    static const char* const names[5] = { "RITUAL", "SIGILS", "PERFORM", "GRIMOIRE", "MASTER" };
    g.setFont (sk::rite::cinzel (11.5f).withExtraKerningFactor (0.18f));
    for (int i = 0; i < 5; ++i)
    {
        const auto col = tabs[(size_t) i] == nullptr ? P.dim.withAlpha (0.4f) : (i == tab ? look::kGold : (i == hoverTab ? P.ink : P.dim));
        g.setColour (col);
        g.drawText (names[i], juce::Rectangle<float> (tabX (i), 16.0f, 78.0f, 32.0f), juce::Justification::centred, false);
    }
    const float ux = ulX + ulW * 0.5f;
    sk::rite::glow (g, { ux, 50.0f }, 32.0f, look::kGold, 0.22f);
    g.setColour (look::kGold);
    g.fillRect (ulX + 12.0f, 49.2f, ulW - 24.0f, 1.6f);
    g.setColour (look::kGoldHi);
    g.fillPath (fx::diamond (2.8f), juce::AffineTransform::translation (ux, 50.0f));

    // footer: the Manifestation, the status line, the version
    const int idx = proc.getPresetIndex();
    juce::String name = juce::isPositiveAndBelow (idx, proc.numPresets()) ? proc.presetName (idx) : juce::String ("Custom");
    if (proc.presetIsEdited()) name += "*";
    float x = 20.0f;
    g.setFont (sk::rite::cinzel (10.0f).withExtraKerningFactor (0.12f));
    if (isBypassed())
    {
        g.setColour (juce::Colour (0xffe0603a));
        g.drawText ("BYPASSED", juce::Rectangle<float> (x, 590.0f, 80.0f, 18.0f), juce::Justification::centredLeft, false);
        x += 80.0f;
    }
    sk::sigilui::draw (g, juce::isPositiveAndBelow (idx, proc.numPresets()) ? proc.presetName (idx) : juce::String ("Custom"), { x, 590.0f, 18.0f, 18.0f }, P.accent, 1.0f);   // the preset's sigil
    x += 22.0f;
    g.setColour (P.dim);
    g.drawFittedText (name.toUpperCase(), juce::Rectangle<int> ((int) x, 590, 236 - (int) x, 18), juce::Justification::centredLeft, 1, 0.7f);
    g.setColour (P.ink.withAlpha (0.72f));
    g.setFont (body (12.0f));
    g.drawFittedText (statusLine(), juce::Rectangle<int> (244, 586, 530, 28), juce::Justification::centred, 2, 0.85f);
    {
        const juce::Rectangle<float> vr ((float) kW - 20.0f - 70.0f, 590.0f, 70.0f, 18.0f);
        g.setColour (P.dim);
        g.setFont (sk::rite::cinzel (9.0f));
        g.drawText (brand::versionLabel(), vr, juce::Justification::centredRight, false);
        brand::mark (brand::versionTag, vr);
    }
}

//==============================================================================
ConfluxWindow::ConfluxWindow (ConfluxProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), content (std::make_unique<ConfluxEditor> (p))
{
    const float sc = juce::jlimit (0.7f, 2.5f, p.uiScale);
    content->setBounds (0, 0, kW, kH);
    addAndMakeVisible (*content);
    setResizable (true, true);
    setResizeLimits ((int) ((float) kW * 0.7f), (int) ((float) kH * 0.7f), (int) ((float) kW * 2.5f), (int) ((float) kH * 2.5f));
    if (auto* cons = getConstrainer()) cons->setFixedAspectRatio ((double) kW / (double) kH);
    setSize (juce::roundToInt ((float) kW * sc), juce::roundToInt ((float) kH * sc));
    ready = true;
}

void ConfluxWindow::resized()
{
    const float sc = (float) getWidth() / (float) kW;
    content->setTransform (juce::AffineTransform::scale (sc));
    if (ready) proc.uiScale = sc;
}
