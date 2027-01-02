#pragma once

// Two other ways to look at a patch, over the canvas. Timing: a lane for every card that burns, to set when it starts and when it is fully
// hot. Rack: no cables, the fire as one dial and the cards in a grid (what the window opens on).

#include "ConflagrationChain.h"
#include "ConflagrationDocs.h"
#include "ConflagrationDice.h"
#include "ConflagrationSkin.h"
#include "ConflagrationArt.h"
#include "SkRite.h"
#include <algorithm>
#include <functional>
#include <map>
#include <string>
#include <vector>

// what both views need from the window
struct ViewHost
{
    std::function<bool()> kindling;
    std::function<void (int id, int k, juce::Point<int>)> dialMenu;
    std::function<void()> edited;                         // the fire's places or times changed
    std::function<void()> close;
    std::function<bool (int)> isLocked; std::function<void (int)> toggleLock;      // a locked card keeps its settings under the dice and Roll
    std::function<juce::File()> cardFolder;                                         // where an effect's saved settings live
    std::function<void (const juce::String& title, std::function<void (juce::String)>)> askName;
    std::function<float()> fireValue; std::function<void (float)> setFireValue; std::function<void (bool)> fireGesture;
};

class ViewPanel : public juce::Component, public juce::TooltipClient, private juce::Timer
{
public:
    ViewPanel (cfl::Graph& g, ViewHost& h) : graph (g), host (h) {}
    void visibilityChanged() override { if (isVisible()) { scroll = 0; startTimerHz (24); } else stopTimer(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& d) override { scroll = juce::jlimit (0, juce::jmax (0, contentH - getHeight() + 60), scroll - (int) (d.deltaY * 240.0f)); repaint(); }
    juce::String getTooltip() override { return {}; }

protected:
    static constexpr float kEmberA = 0.95f;
    static juce::Colour ember() { return juce::Colour (0xffd9481f).withAlpha (kEmberA); }
    juce::Rectangle<int> closeRect() const { return { getWidth() - 146, 14, 128, 28 }; }
    void frame (juce::Graphics& g, const char* title, const char* words)
    {
        const auto& P = sk::rite::pal();
        sk::gm::panel (g, getLocalBounds().toFloat().reduced (2.0f), 12.0f, juce::Colour (sk::gm::theme().panel), 0.66f, 0.2f, {}, false);
        g.setColour (P.ink); g.setFont (sk::gm::book (24.0f)); g.drawText (title, 22, 12, 220, 30, juce::Justification::centredLeft, false);
        g.setColour (P.dim); g.setFont (sk::gm::italic (15.0f)); g.drawText (words, 230, 14, getWidth() - 400, 28, juce::Justification::centredLeft, true);
        const auto r = closeRect().toFloat(); sk::gm::key (g, r, false, false); g.setColour (sk::gm::keyInk (false)); g.setFont (sk::gm::book (15.0f)); g.drawText ("Back", r, juce::Justification::centred, false);
    }
    // the cards that burn, in the order the fire reaches them
    std::vector<int> burning() const
    {
        std::vector<int> ids;
        for (int id : graph.ids()) if (graph.catchesAt (id) >= 0.0) ids.push_back (id);
        std::stable_sort (ids.begin(), ids.end(), [this] (int a, int b) { return graph.catchesAt (a) < graph.catchesAt (b); });
        return ids;
    }
    cfl::Graph& graph; ViewHost& host; int scroll = 0, contentH = 0;

private:
    void timerCallback() override { repaint(); }
};

//==============================================================================
class TimingPanel : public ViewPanel
{
public:
    using ViewPanel::ViewPanel;
    void paint (juce::Graphics& g) override
    {
        const auto& P = sk::rite::pal();
        frame (g, "Timing", "Drag a bar or its ends: when a card starts to burn, and when it is fully hot. Double-click: back to the cables' order.");
        const auto ids = burning();
        contentH = (int) ids.size() * kLane + 20;
        if (ids.empty()) { g.setColour (P.dim); g.setFont (sk::gm::italic (19.0f)); g.drawText ("Nothing in this patch burns yet.", getLocalBounds(), juce::Justification::centred, false); return; }
        juce::Graphics::ScopedSaveState clip (g); g.reduceClipRegion (0, 52, getWidth(), getHeight() - 60);
        for (int i = 0; i < (int) ids.size(); ++i)
        {
            const int id = ids[(size_t) i]; const auto t = track (i);
            float a = 0.0f, b = 1.0f; graph.burnSpan (id, a, b);
            float oa, ob; const bool own = graph.timing (id, oa, ob);
            g.setColour (P.ink); g.setFont (sk::gm::book (19.0f)); g.drawText (graph.get (id)->title(), 24, (int) t.getY() - 2, 170, (int) t.getHeight() + 4, juce::Justification::centredLeft, true);
            g.setColour (juce::Colour (sk::gm::screenTheme().well)); g.fillPath (sk::gm::cut (t, 4.0f));
            g.setColour (sk::gm::gold (0.45f)); g.strokePath (sk::gm::cut (t, 4.0f), juce::PathStrokeType (1.0f));
            const auto seg = juce::Rectangle<float> (t.getX() + t.getWidth() * a, t.getY() + 3.0f, juce::jmax (8.0f, t.getWidth() * (b - a)), t.getHeight() - 6.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a2014), seg.getX(), seg.getY(), ember().withAlpha (own ? 1.0f : 0.6f), seg.getRight(), seg.getY(), false));
            g.fillRect (seg);
            g.setColour (P.ink.withAlpha (own ? 1.0f : 0.55f)); g.fillRect (seg.getX() - 2.0f, t.getY() + 1.0f, 5.0f, t.getHeight() - 2.0f); g.fillRect (seg.getRight() - 3.0f, t.getY() + 1.0f, 5.0f, t.getHeight() - 2.0f);
            g.setColour (own ? P.ink : P.dim); g.setFont (sk::gm::italic (15.0f));
            g.drawText (own ? juce::String (juce::roundToInt (a * 100.0f)) + " to " + juce::String (juce::roundToInt (b * 100.0f)) + " %" : juce::String ("by the cables"),
                        juce::Rectangle<float> (t.getRight() + 12.0f, t.getY(), 120.0f, t.getHeight()), juce::Justification::centredLeft, false);
        }
        const float fire = juce::jlimit (0.0f, 1.0f, graph.fire()); const auto t0 = track (0);
        g.setColour (juce::Colour (0xffffe6b4)); g.fillRect (t0.getX() + t0.getWidth() * fire - 1.0f, t0.getY() - 4.0f, 2.0f, (float) ids.size() * (float) kLane);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        part = 0;
        if (closeRect().contains (e.getPosition())) { host.close(); return; }
        const auto ids = burning();
        for (int i = 0; i < (int) ids.size(); ++i)
        {
            const auto t = track (i).expanded (8.0f, 6.0f);
            if (! t.contains (e.position)) continue;
            held = ids[(size_t) i]; a0 = 0.0f; b0 = 1.0f; graph.burnSpan (held, a0, b0);
            const auto tr = track (i); const float xa = tr.getX() + tr.getWidth() * a0, xb = tr.getX() + tr.getWidth() * b0, x = e.position.x;
            part = std::abs (x - xa) < 9.0f ? 1 : std::abs (x - xb) < 9.0f ? 2 : x > xa && x < xb ? 3 : 0;
            trackW = tr.getWidth(); return;
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (part == 0 || graph.get (held) == nullptr) return;
        const float d = std::round ((float) e.getDistanceFromDragStartX() / trackW * 100.0f) * 0.01f;
        float a = a0, b = b0;
        if (part == 1) a = juce::jlimit (0.0f, b0 - 0.05f, a0 + d);
        else if (part == 2) b = juce::jlimit (a0 + 0.05f, 1.0f, b0 + d);
        else { const float s = juce::jlimit (-a0, 1.0f - b0, d); a = a0 + s; b = b0 + s; }
        graph.setTiming (held, a, b); repaint();
    }
    void mouseUp (const juce::MouseEvent& e) override { if (part != 0 && e.getDistanceFromDragStart() > 2) host.edited(); part = 0; }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto ids = burning();
        for (int i = 0; i < (int) ids.size(); ++i)
            if (track (i).expanded (8.0f, 6.0f).contains (e.position)) { graph.setTiming (ids[(size_t) i], -1.0f, -1.0f); host.edited(); repaint(); return; }
    }

private:
    static constexpr int kLane = 38;
    juce::Rectangle<float> track (int i) const { return { 200.0f, 60.0f + (float) (i * kLane - scroll), (float) getWidth() - 350.0f, 26.0f }; }
    int held = -1, part = 0; float a0 = 0.0f, b0 = 1.0f, trackW = 1.0f;
};

//==============================================================================
// The rack: the fire as one big dial, then the sounding cards in signal order, four to a row. Each dial is set in its middle; its outer ring
// is where the fire takes it. The empty slot adds a card from a grid of pictures.
class RackPanel : public ViewPanel
{
public:
    using ViewPanel::ViewPanel;
    void visibilityChanged() override { picking = false; swapId = -1; ViewPanel::visibilityChanged(); }
    void openPicker (int swap = -1) { swapId = swap; picking = true; setWantsKeyboardFocus (true); if (isShowing()) grabKeyboardFocus(); repaint(); }

    void paint (juce::Graphics& g) override
    {
        const auto& P = sk::rite::pal();
        chain = line();
        if (soloId >= 0 && (graph.get (soloId) == nullptr || graph.isOff (soloId))) { soloId = -1; wasOff.clear(); }
        const int n = (int) chain.ids.size(), slots = juce::jmax (8, (n + 1 + 3) / 4 * 4), cells = 1 + slots;
        contentH = (slots / 4) * (cellH() + kGap) - 44;
        for (int t = 0; t < cells; ++t)
        {
            const auto r = cell (t);
            if (r.getBottom() < 0.0f || r.getY() > (float) getHeight()) continue;
            if (t == 0) paintMacro (g, r);
            else if (t <= n) paintCard (g, r, chain.ids[(size_t) (t - 1)]);
            else
            {
                cfl::skin::faceplate (g, r, 100 + t, 0.55f);
                if (t != n + 1) cfl::skin::sigil (g, r.getCentre(), 22.0f, t % 5, cfl::skin::etch (0.16f));
                if (t == n + 1)
                {
                    g.setColour (over == kPlus ? P.ink : P.dim); g.setFont (sk::gm::book (54.0f)); g.drawText ("+", r.translated (0.0f, -14.0f), juce::Justification::centred, false);
                    g.setFont (sk::gm::italic (17.0f)); g.drawText ("Add an effect", r.translated (0.0f, 34.0f), juce::Justification::centred, false);
                }
            }
        }
        if (chain.serial) paintCables (g, n);
        if (! chain.serial && n > 0) { g.setColour (P.dim); g.setFont (sk::gm::italic (13.0f)); g.drawText ("This patch branches: reorder and remove it in the patch view.", 12, getHeight() - 17, getWidth() - 24, 15, juce::Justification::centredRight, false); }
        if (dragId >= 0 && moved)
        {
            g.setColour (ember()); const auto r = cell (1 + dropAt); g.strokePath (sk::gm::cut (r.reduced (1.0f), 10.0f), juce::PathStrokeType (2.5f));
        }
        if (picking) paintPicker (g);
    }

    void mouseMove (const juce::MouseEvent& e) override { const int w = picking ? pickAt (e.position) : plusHit (e.position) ? kPlus : diceAllBox (cell (0)).contains (e.position) ? kDiceAll : -1; if (w != over) { over = w; repaint(); } }

    void mouseDown (const juce::MouseEvent& e) override
    {
        part = 0; held = -1; dragId = -1; moved = false;
        chain = line();
        if (picking)
        {
            const int i = pickAt (e.position); picking = false; over = -1;
            if (i >= 0)
            {
                const int made = swapId >= 0 ? cfl::chain::replace (graph, swapId, kEffects[i]) : cfl::chain::insert (graph, kEffects[i], (int) chain.ids.size());
                if (made >= 0) host.edited();
            }
            swapId = -1; repaint(); return;
        }
        if (plusHit (e.position)) { openPicker(); return; }
        if (diceAllBox (cell (0)).contains (e.position)) { diceAll(); return; }
        for (int b = 0; b < 2; ++b) if (takeBar (cell (0), b).contains (e.position))
        {
            if (e.mods.isPopupMenu()) { if (b == 0) graph.setMixHot (-1.0f); else graph.setOutHot (cfl::Graph::kNoHot); host.edited(); repaint(); return; }
            part = b == 0 ? kMixBar : kOutBar; setBar (e.position.x); return;
        }
        if (macroHit (e.position)) { part = kFire; v0 = host.fireValue(); host.fireGesture (true); return; }
        const int t = cardAt (e.position); if (t < 0) return;
        const int id = chain.ids[(size_t) t]; const auto r = cell (t + 1); auto* m = graph.get (id);
        if (powerBox (r).contains (e.position)) { graph.setOff (id, ! graph.isOff (id)); host.edited(); repaint(); return; }
        if (soloBox (r).contains (e.position)) { solo (id); return; }
        if (diceBox (r).contains (e.position)) { cfl::dice::card (graph, id, nextSeed()); host.edited(); repaint(); return; }
        if (chain.serial && closeBox (r).contains (e.position)) { if (cfl::chain::remove (graph, id)) host.edited(); repaint(); return; }
        if (pageBox (r).contains (e.position) && pages (id) > 1) { page[id] = (pageOf (id) + 1) % pages (id); repaint(); return; }
        if (e.position.y < r.getY() + kHeadH)
        {
            if (e.mods.isPopupMenu()) { cardMenu (id, t); return; }
            if (chain.serial) { dragId = id; dropAt = t; }
            return;
        }
        int k; bool ring;
        if (! dialHit (e.position, r, id, k, ring)) return;
        if (e.mods.isPopupMenu()) { host.dialMenu (id, k, e.getScreenPosition()); return; }
        const auto pd = m->params(); const bool two = pd[(size_t) k].names != nullptr && pd[(size_t) k].nNames == 2;
        if (two)
        {
            if (ring) { if (graph.hotPlace (id, k) >= 0.0f) graph.usualHot (id, k); else graph.setHotPlace (id, k, m->base (k) > 0.5f ? 0.25f : 0.75f); host.edited(); }
            else { graph.mark(); m->setParam (k, m->base (k) > 0.5f ? 0.25f : 0.75f); }
            repaint(); return;
        }
        held = id; heldK = k; part = ring ? kRing : kDial; marked = false;
        v0 = ring && m->hotShown (k) >= 0.0f ? m->hotShown (k) : m->base (k);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragId >= 0)
        {
            if (e.getDistanceFromDragStart() > 8) moved = true;
            const int t = cardAt (e.position); if (t >= 0) dropAt = t;
            repaint(); return;
        }
        if (part == kMixBar || part == kOutBar) { setBar (e.position.x); return; }
        if (part == 0 || e.getDistanceFromDragStart() < 3) return;
        float v = juce::jlimit (0.0f, 1.0f, v0 - (float) e.getDistanceFromDragStartY() / 160.0f);
        if (part == kFire) { host.setFireValue (v); repaint(); return; }
        auto* m = graph.get (held); if (m == nullptr) return;
        const auto pd = m->params();
        if (pd[(size_t) heldK].names != nullptr) { const int n = pd[(size_t) heldK].nNames; v = cfl::stepValue (cfl::stepOf (v, n), n); }
        if (part == kRing) graph.setHotPlace (held, heldK, v); else { if (! marked) { graph.mark(); marked = true; } m->setParam (heldK, v); }
        repaint();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (part == kFire) host.fireGesture (false);
        if (part == kRing && e.getDistanceFromDragStart() >= 3) host.edited();
        if (part == kMixBar || part == kOutBar) host.edited();
        if (dragId >= 0 && moved && cfl::chain::move (graph, dragId, dropAt)) host.edited();
        else if (dragId >= 0 && ! moved && canSwap (dragId) && e.position.x < diceBox (cell (cardAt (e.position) + 1)).getX() - 2.0f) { const int id = dragId; dragId = -1; part = 0; openPicker (id); return; }
        part = 0; held = -1; dragId = -1; moved = false; repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (macroHit (e.position)) { host.fireGesture (true); host.setFireValue (0.0f); host.fireGesture (false); repaint(); return; }
        for (int b = 0; b < 2; ++b) if (takeBar (cell (0), b).contains (e.position)) { if (b == 0) graph.setMixHot (-1.0f); else graph.setOutHot (cfl::Graph::kNoHot); host.edited(); repaint(); return; }
        const int t = cardAt (e.position); if (t < 0) return;
        const int id = chain.ids[(size_t) t]; int k; bool ring;
        if (! dialHit (e.position, cell (t + 1), id, k, ring)) return;
        if (ring) { graph.usualHot (id, k); host.edited(); } else { graph.mark(); graph.get (id)->setParam (k, graph.get (id)->params()[(size_t) k].def); }
        repaint();
    }

    bool keyPressed (const juce::KeyPress& k) override { if (picking && k == juce::KeyPress::escapeKey) { picking = false; swapId = -1; repaint(); return true; } return false; }

    juce::String getTooltip() override
    {
        if (dragId >= 0 || part != 0) return {};
        const auto p = getMouseXYRelative().toFloat();
        if (picking) { const int i = pickAt (p); return i >= 0 ? juce::String (cfl::blurbOf (kEffects[i])) : juce::String(); }
        if (diceAllBox (cell (0)).contains (p)) return "Dice the settings: new dials and new places for the fire on every card that is not locked. The cards and their order stay.";
        if (takeBar (cell (0), 0).contains (p)) return "Drag: where the fire takes Mix. Double-click or right-click: Mix stays put.";
        if (takeBar (cell (0), 1).contains (p)) return "Drag: where the fire takes Output. Double-click or right-click: Output stays put.";
        if (macroHit (p)) return "The fire. Drag it up and every dial travels toward its ring.";
        const auto c = line(); const int t = cardAt (p);
        if (t < 0 || t >= (int) c.ids.size()) return {};
        const int id = c.ids[(size_t) t]; int k; bool ring;
        const auto r = cell (t + 1);
        if (powerBox (r).contains (p)) return "Switch this effect off or on.";
        if (diceBox (r).contains (p)) return "Dice this effect's settings.";
        if (soloBox (r).contains (p)) return "Hear this effect alone: the others are switched off until you press it again.";
        if (p.y < r.getY() + kHeadH && canSwap (id) && p.x < diceBox (r).getX() - 2.0f) return "Click the name to swap the effect, drag it to move it, right-click for more.";
        if (dialHit (p, r, id, k, ring))
            return juce::String (cfl::paramHelp (graph.get (id)->type(), k)) + (ring ? "\nRing: drag to set where the fire takes it. Double-click: the usual place." : "\nMiddle: the dial as you play it. Outer ring: where the fire takes it.");
        return juce::String (cfl::blurbOf (graph.get (id)->type()));
    }

private:
    static constexpr int kGap = 10, kHeadH = 38, kPlus = 100, kDial = 1, kRing = 2, kFire = 3, kMixBar = 4, kOutBar = 5, kDiceAll = 101, kCount = 16;
    static inline const char* const kEffects[kCount] = { "filter", "drive", "scorch", "altar", "scythe", "pitch", "echo", "canticle", "mimic", "reverb", "crypt", "labyrinth", "seize", "gutter", "noise", "tone" };

    int cellH() const { return juce::jmax (220, (getHeight() - 20 - kGap) / 2); }
    // the fire stands as a column in the middle; the cards fill two columns on each side of it, read across, row by row
    juce::Rectangle<float> cell (int t) const
    {
        const float w = (float) (getWidth() - 6 * kGap) / 5.4f, fw = w * 1.4f;
        if (t == 0) return { (float) kGap * 3.0f + w * 2.0f, (float) kGap, fw, (float) (cellH() * 2 + kGap) };
        const int s = t - 1, c = s % 4;
        const float x = (float) kGap + (float) c * (w + (float) kGap) + (c > 1 ? fw + (float) kGap : 0.0f);
        return { x, (float) (kGap + (s / 4) * (cellH() + kGap) - scroll), w, (float) cellH() };
    }
    // the signal's road: a jack at each side of a card and a short lead to the next one (behind the fire across the middle)
    void paintCables (juce::Graphics& g, int n) const
    {
        for (int t = 1; t <= n; ++t)
        {
            const auto r = cell (t); const float y = r.getCentreY();
            if ((t - 1) % 4 != 3 && t < n) { const float to = (t - 1) % 4 == 1 ? r.getRight() + (float) kGap : cell (t + 1).getX(); g.setColour (ember().withAlpha (0.85f)); g.fillRect (r.getRight() - 2.0f, y - 1.5f, to - r.getRight() + 4.0f, 3.0f); }
            cfl::skin::jack (g, { r.getX() + 1.0f, y }, 6.0f, ! graph.isOff (chain.ids[(size_t) (t - 1)]));
            cfl::skin::jack (g, { r.getRight() - 1.0f, y }, 6.0f, ! graph.isOff (chain.ids[(size_t) (t - 1)]));
        }
    }
    static juce::Rectangle<float> powerBox (juce::Rectangle<float> r) { return { r.getX() + 8.0f, r.getY() + 8.0f, 24.0f, 24.0f }; }
    static juce::Rectangle<float> closeBox (juce::Rectangle<float> r) { return { r.getRight() - 32.0f, r.getY() + 8.0f, 24.0f, 24.0f }; }
    static juce::Rectangle<float> soloBox (juce::Rectangle<float> r) { return { r.getRight() - 56.0f, r.getY() + 8.0f, 22.0f, 24.0f }; }
    static juce::Rectangle<float> diceBox (juce::Rectangle<float> r) { return { r.getRight() - 82.0f, r.getY() + 8.0f, 24.0f, 24.0f }; }
    static juce::Rectangle<float> pageBox (juce::Rectangle<float> r) { return { r.getRight() - 46.0f, r.getBottom() - 17.0f, 42.0f, 15.0f }; }
    static juce::Rectangle<float> diceAllBox (juce::Rectangle<float> r) { return { r.getRight() - 38.0f, r.getY() + 8.0f, 26.0f, 24.0f }; }
    static juce::Rectangle<float> takeBar (juce::Rectangle<float> r, int b) { return { r.getX() + 16.0f, r.getBottom() - 58.0f + (float) b * 26.0f, r.getWidth() - 32.0f, 21.0f }; }
    static void drawDie (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour c)
    {
        const auto r = box.withSizeKeepingCentre (14.0f, 14.0f); g.setColour (c); g.drawRoundedRectangle (r, 3.0f, 1.3f);
        for (float t : { 0.28f, 0.5f, 0.72f }) g.fillEllipse (r.getX() + r.getWidth() * t - 1.3f, r.getY() + r.getHeight() * t - 1.3f, 2.6f, 2.6f);
    }
    bool canSwap (int id) const { const auto c = line(); const auto it = std::find (c.ids.begin(), c.ids.end(), id); return c.serial && it != c.ids.end() && it - c.ids.begin() >= cfl::chain::lead (c) && ! cfl::chain::isType (graph, id, "nave"); }
    unsigned nextSeed() { return ++seed + juce::Time::getMillisecondCounter(); }
    void diceAll()
    {
        cfl::Graph::OneStep step (graph); const unsigned s = nextSeed();
        for (int id : line().ids) if (! host.isLocked (id)) cfl::dice::card (graph, id, s);
        host.edited(); repaint();
    }
    // solo: every other card of the line off, and back as it was
    void solo (int id)
    {
        const bool same = soloId == id;
        for (const auto& kv : wasOff) if (graph.get (kv.first) != nullptr) graph.setOff (kv.first, kv.second);
        wasOff.clear(); soloId = -1;
        if (! same)
        {
            const auto c = line();
            for (int t = cfl::chain::lead (c); t < (int) c.ids.size(); ++t)
            {
                const int q = c.ids[(size_t) t]; if (cfl::chain::isType (graph, q, "nave")) continue;
                wasOff[q] = graph.isOff (q); graph.setOff (q, q != id);
            }
            soloId = id;
        }
        host.edited(); repaint();
    }
    void setBar (float x)
    {
        const auto r = takeBar (cell (0), part == kMixBar ? 0 : 1); const float v = juce::jlimit (0.0f, 1.0f, (x - r.getX()) / r.getWidth());
        if (part == kMixBar) graph.setMixHot (v); else graph.setOutHot (-24.0f + 36.0f * v);
        repaint();
    }

    cfl::chain::Chain line() const
    {
        auto c = cfl::chain::read (graph);
        if (c.out >= 0 && cfl::chain::isType (graph, c.out, "nave")) c.ids.push_back (c.out);
        return c;
    }
    // the control cards that move this one (their cables are only in the patch view)
    juce::String movers (int id) const
    {
        juce::StringArray names;
        for (const auto& f : graph.allFuses())
            if (f.tm == id && (f.tp >= cfl::kParamBase || graph.insOf (id)[(size_t) f.tp].type != cfl::Sig::Audio) && graph.get (f.fm) != nullptr) names.addIfNotAlreadyThere (graph.get (f.fm)->title());
        return names.joinIntoString (", ");
    }
    // the four dials a card shows first; the rest are a page further on
    std::vector<int> order (int id) const
    {
        static const std::map<std::string, std::vector<std::string>> first = {
            { "filter", { "cut", "res", "drive", "mode" } }, { "scorch", { "drive", "char", "filter", "mix" } }, { "crypt", { "size", "decay", "rev", "mix" } },
            { "mimic", { "rate", "repeats", "halo", "mix" } }, { "canticle", { "time", "fb", "pitch", "mix" } }, { "echo", { "time", "fb", "tone", "mix" } },
            { "seize", { "hold", "length", "shorten", "mix" } }, { "scythe", { "thresh", "ratio", "release", "gain" } }, { "labyrinth", { "size", "decay", "color", "mix" } } };
        auto* m = graph.get (id); const auto pd = m->params(); std::vector<int> ks;
        const auto it = first.find (m->type());
        if (it != first.end()) for (const auto& name : it->second) for (int k = 0; k < (int) pd.size(); ++k) if (name == pd[(size_t) k].id) ks.push_back (k);
        for (int k = 0; k < (int) pd.size(); ++k) if (std::find (ks.begin(), ks.end(), k) == ks.end()) ks.push_back (k);
        return ks;
    }
    int pages (int id) const { return juce::jmax (1, (graph.get (id)->paramCount() + 3) / 4); }
    int pageOf (int id) const { const auto it = page.find (id); return it == page.end() ? 0 : juce::jmin (it->second, pages (id) - 1); }
    std::vector<int> shown (int id) const
    {
        const auto all = order (id); std::vector<int> ks;
        for (int i = pageOf (id) * 4; i < (int) all.size() && (int) ks.size() < 4; ++i) ks.push_back (all[(size_t) i]);
        return ks;
    }
    juce::Point<float> dialAt (juce::Rectangle<float> r, int j, int n) const
    {
        const float row = (r.getHeight() - (float) kHeadH) * 0.5f;
        const float x = n == 1 ? 0.5f : (n == 3 && j == 2) ? 0.5f : (j % 2 == 0 ? 0.28f : 0.72f);
        const float y = n <= 2 ? row : row * ((float) (j / 2) + 0.5f);
        return { r.getX() + r.getWidth() * x, r.getY() + (float) kHeadH + y - 8.0f };
    }
    bool dialHit (juce::Point<float> p, juce::Rectangle<float> r, int id, int& k, bool& ring) const
    {
        const auto ks = shown (id);
        for (int j = 0; j < (int) ks.size(); ++j)
        {
            const float d = dialAt (r, j, (int) ks.size()).getDistanceFrom (p);
            if (d < 48.0f) { k = ks[(size_t) j]; ring = d > 27.0f; return true; }
        }
        return false;
    }
    int cardAt (juce::Point<float> p) const
    {
        const auto c = line();
        for (int t = 0; t < (int) c.ids.size(); ++t) if (cell (t + 1).contains (p)) return t;
        return -1;
    }
    bool plusHit (juce::Point<float> p) const { return cell ((int) line().ids.size() + 1).contains (p); }
    juce::Point<float> macroCentre (juce::Rectangle<float> r) const { return { r.getCentreX(), r.getY() + (r.getHeight() - 30.0f) * 0.49f }; }
    float macroR (juce::Rectangle<float> r) const { return juce::jmin (r.getWidth() * 0.44f, (r.getHeight() - 170.0f) * 0.5f); }
    bool macroHit (juce::Point<float> p) const { const auto r = cell (0); return macroCentre (r).getDistanceFrom (p) < macroR (r) + 20.0f; }

    void paintMacro (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const auto& P = sk::rite::pal();
        cfl::skin::faceplate (g, r, 3);
        g.setColour (P.ink); g.setFont (sk::gm::book (20.0f).withExtraKerningFactor (0.4f)); g.drawText ("FIRE", r.withHeight ((float) kHeadH).reduced (12.0f, 0.0f), juce::Justification::centred, false);
        drawDie (g, diceAllBox (r), over == kDiceAll ? P.ink : P.dim);
        for (int b = 0; b < 2; ++b)
        {
            const auto bar = takeBar (r, b); const float mv = graph.mixHot(), ov = graph.outHot();
            const bool on = b == 0 ? mv > cfl::Graph::kNoHot : ov > cfl::Graph::kNoHot;
            const float v = ! on ? 0.0f : b == 0 ? mv : (ov + 24.0f) / 36.0f;
            g.setColour (juce::Colour (sk::gm::screenTheme().well)); g.fillPath (sk::gm::cut (bar, 3.0f));
            if (on) { g.setColour (ember().withAlpha (0.45f)); g.fillRect (bar.getX() + 2.0f, bar.getY() + 2.0f, (bar.getWidth() - 4.0f) * v, bar.getHeight() - 4.0f); }
            g.setColour (sk::gm::gold (on ? 0.6f : 0.3f)); g.strokePath (sk::gm::cut (bar, 3.0f), juce::PathStrokeType (1.0f));
            g.setFont (sk::gm::italic (13.0f)); g.setColour (on ? juce::Colour (0xfff2e6c8) : juce::Colour (0xffa9a08c));
            g.drawText (b == 0 ? "Fire takes Mix" : "Fire takes Output", bar.reduced (8.0f, 0.0f), juce::Justification::centredLeft, false);
            g.drawText (! on ? juce::String ("nowhere") : b == 0 ? juce::String (juce::roundToInt (mv * 100.0f)) + " %" : juce::String (ov, 1) + " dB", bar.reduced (8.0f, 0.0f), juce::Justification::centredRight, false);
        }
        const auto c = macroCentre (r); const float rad = macroR (r), fire = juce::jlimit (0.0f, 1.0f, graph.fire()), from = -sk::rite::kPi * 0.75f, span = sk::rite::kPi * 1.5f;
        if (fire > 0.0f) sk::rite::glow (g, c, rad, cfl::skin::blood(), 0.2f + 0.5f * fire);
        if (cfl::skin::day()) { g.setColour (juce::Colour (0xff141211)); g.fillEllipse (c.x - rad - 14.0f, c.y - rad - 14.0f, rad * 2.0f + 28.0f, rad * 2.0f + 28.0f); }
        cfl::skin::pentagram (g, c, rad, fire);
        cfl::skin::ram (g, c.translated (0.0f, rad * 0.02f), rad * 1.0f, 0.9f + 0.1f * fire);
        if (fire > 0.0f) sk::rite::arc (g, c, rad + 10.0f, from, from + span * fire, juce::Colour (0xffff7a3a), 3.5f);
        static const int element[5] = { 0, 1, 3, 2, 4 };
        for (int i = 0; i < 5; ++i)
        {
            const auto at = cfl::skin::starPoint (c, rad, i); const bool lit = fire >= 0.2f * (float) i + 0.001f;
            g.setColour (juce::Colour (0xff070606)); g.fillEllipse (at.x - 10.0f, at.y - 10.0f, 20.0f, 20.0f);
            g.setColour (lit ? juce::Colour (0xffff7a3a) : cfl::skin::etch (0.8f)); g.drawEllipse (at.x - 10.0f, at.y - 10.0f, 20.0f, 20.0f, 1.0f);
            cfl::skin::sigil (g, at, 5.0f, element[i], lit ? juce::Colour (0xffffc9a0) : juce::Colour (0xffb9b2a8), 1.0f);
        }
        const auto box = juce::Rectangle<float> (72.0f, 27.0f).withCentre ({ c.x, juce::jmin (c.y + rad + 30.0f, r.getBottom() - 78.0f) });
        g.setColour (juce::Colour (0xff070606).withAlpha (0.92f)); g.fillRoundedRectangle (box, 3.0f); g.setColour (cfl::skin::etch (0.7f)); g.drawRoundedRectangle (box, 3.0f, 1.0f);
        g.setColour (juce::Colour (0xffded8cd)); g.setFont (sk::gm::book (18.0f)); g.drawText (juce::String (juce::roundToInt (fire * 100.0f)) + " %", box, juce::Justification::centred, false);
    }

    void paintCard (juce::Graphics& g, juce::Rectangle<float> r, int id)
    {
        const auto& P = sk::rite::pal();
        auto* m = graph.get (id); const bool off = graph.isOff (id), proof = graph.isFireproof (id); const float heat = graph.heatOf (id);
        cfl::skin::faceplate (g, r, 11 + id);
        if (heat > 0.01f && ! off) { g.setColour (ember().withAlpha (0.2f + 0.7f * heat)); g.drawRoundedRectangle (r.reduced (1.0f), 3.0f, 2.0f); }
        const auto pb = powerBox (r).reduced (5.5f);
        g.setColour (juce::Colour (0xff070606)); g.fillEllipse (pb.expanded (2.5f)); g.setColour (cfl::skin::etch (0.9f)); g.drawEllipse (pb.expanded (2.5f), 1.0f);
        if (! off) { sk::rite::glow (g, pb.getCentre(), 12.0f, cfl::skin::blood(), 0.6f); g.setColour (juce::Colour (0xffe0412a)); g.fillEllipse (pb.reduced (1.5f)); }
        const float titleW = r.getWidth() - 38.0f - 90.0f;
        g.setColour (off ? P.dim : P.ink); g.setFont (sk::gm::book (21.0f)); g.drawText (m->title(), juce::Rectangle<float> (r.getX() + 38.0f, r.getY() + 6.0f, titleW, 28.0f), juce::Justification::centredLeft, true);
        if (host.isLocked (id))
        {
            const float lx = r.getX() + 44.0f + juce::jmin (titleW - 16.0f, juce::GlyphArrangement::getStringWidth (sk::gm::book (21.0f), m->title()) + 4.0f), ly = r.getY() + 20.0f;
            g.setColour (P.ink); g.fillRect (lx, ly - 2.0f, 9.0f, 8.0f); juce::Path a; a.addCentredArc (lx + 4.5f, ly - 2.0f, 3.0f, 3.5f, 0.0f, -sk::rite::kPi * 0.5f, sk::rite::kPi * 0.5f, true); g.strokePath (a, juce::PathStrokeType (1.4f));
        }
        drawDie (g, diceBox (r), P.dim);
        { const bool on = soloId == id; if (on) { g.setColour (ember()); g.fillPath (sk::gm::cut (soloBox (r).reduced (1.0f, 3.0f), 3.0f)); } g.setColour (on ? juce::Colour (0xff1a0d08) : P.dim); g.setFont (sk::gm::book (15.0f)); g.drawText ("S", soloBox (r), juce::Justification::centred, false); }
        if (const auto by = movers (id); by.isNotEmpty() || proof) { g.setColour (P.dim); g.setFont (sk::gm::italic (12.0f)); g.drawText (by.isNotEmpty() ? "moved by " + by : juce::String ("kept from the fire"), juce::Rectangle<float> (r.getX() + 38.0f, r.getBottom() - 18.0f, r.getWidth() - 96.0f, 14.0f), juce::Justification::centred, false); }
        g.setColour (P.dim); g.setFont (sk::gm::book (14.0f));
        if (pages (id) > 1) g.setFont (sk::gm::book (12.5f)); g.drawText (juce::String (pageOf (id) + 1) + " of " + juce::String (pages (id)) + " \xc2\xbb", pageBox (r), juce::Justification::centred, false);
        if (chain.serial) { g.setFont (sk::gm::book (19.0f)); g.drawText (juce::String::fromUTF8 ("\xc3\x97"), closeBox (r), juce::Justification::centred, false); }
        g.setColour (sk::gm::gold (0.25f)); g.fillRect (r.getX() + 10.0f, r.getY() + (float) kHeadH - 1.0f, r.getWidth() - 20.0f, 1.0f);

        const auto pd = m->params(); const auto ks = shown (id);
        const float a = off ? 0.4f : 1.0f, from = -sk::rite::kPi * 0.75f, span = sk::rite::kPi * 1.5f;
        // the dials stand on a ring, with the card's element in the middle
        if (! ks.empty())
        {
            juce::Point<float> mid; for (int j = 0; j < (int) ks.size(); ++j) mid += dialAt (r, j, (int) ks.size()); mid /= (float) ks.size();
            if (ks.size() == 1) mid.y = dialAt (r, 0, 1).y;
            const float ring = ks.size() == 1 ? 62.0f : mid.getDistanceFrom (dialAt (r, 0, (int) ks.size()));
            g.setColour (cfl::skin::etch (0.26f * a)); g.drawEllipse (mid.x - ring, mid.y - ring, ring * 2.0f, ring * 2.0f, 1.0f); g.drawEllipse (mid.x - ring - 4.0f, mid.y - ring - 4.0f, ring * 2.0f + 8.0f, ring * 2.0f + 8.0f, 0.8f);
            for (int j = 0; j < (int) ks.size() && ks.size() > 2; ++j) g.drawLine ({ mid, dialAt (r, j, (int) ks.size()) }, 0.8f);
            if (ks.size() > 1) { g.setColour (cfl::skin::plate()); g.fillEllipse (mid.x - 19.0f, mid.y - 19.0f, 38.0f, 38.0f); }
            cfl::skin::sigil (g, ks.size() == 1 ? mid.translated (0.0f, -ring - 2.0f) : mid, ks.size() == 1 ? 9.0f : 13.0f, cfl::skin::elementOf (m->type()), cfl::skin::bone (0.55f * a));
        }
        for (int j = 0; j < (int) ks.size(); ++j)
        {
            const int k = ks[(size_t) j]; const auto c = dialAt (r, j, (int) ks.size());
            const float v = m->base (k), now = m->param (k), to = m->hotShown (k);
            g.setColour (cfl::skin::plate()); g.fillEllipse (c.x - 38.0f, c.y - 38.0f, 76.0f, 76.0f);
            sk::rite::arc (g, c, 28.0f, from, from + span, cfl::skin::etch (0.35f * a), 1.2f);
            sk::rite::arc (g, c, 28.0f, from, from + span * v, cfl::skin::bone (0.65f * a), 2.0f);
            sk::rite::arc (g, c, 36.0f, from, from + span, cfl::skin::etch (0.18f * a), 1.0f);
            if (to >= 0.0f) { sk::rite::arc (g, c, 36.0f, from + span * std::min (v, to), from + span * std::max (v, to), ember().withAlpha (a), 4.0f); sk::gm::diamond (g, sk::rite::onCircle (c, 36.0f, from + span * to), 5.0f, juce::Colour (0xffffe6b4).withAlpha (a)); }
            cfl::skin::cap (g, c, 23.0f, from + span * now, a);
            const float value = part == kRing && held == id && heldK == k && to >= 0.0f ? to : v;
            const auto text = m->valueText (k, value);
            const juce::String val = pd[(size_t) k].names != nullptr ? juce::String (pd[(size_t) k].names[cfl::stepOf (value, pd[(size_t) k].nNames)]) : text.empty() ? juce::String (juce::roundToInt (value * 100.0f)) + "%" : juce::String (text);
            g.setColour (juce::Colour (0xffded8cd).withAlpha (a)); g.setFont (sk::gm::book (13.5f)); g.drawFittedText (val, juce::Rectangle<float> (c.x - 21.0f, c.y - 9.0f, 42.0f, 18.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
            g.setColour (P.ink.withAlpha (a)); g.setFont (sk::gm::book (14.5f)); g.drawText (pd[(size_t) k].name, juce::Rectangle<float> (c.x - 55.0f, c.y + 36.0f, 110.0f, 17.0f), juce::Justification::centred, true);
        }
    }

    juce::Rectangle<float> pickBox (int i) const
    {
        const float w = juce::jmin (148.0f, ((float) getWidth() - 24.0f) / 8.0f - 8.0f), h = 104.0f, x0 = ((float) getWidth() - 8.0f * (w + 8.0f) + 8.0f) * 0.5f, y0 = ((float) getHeight() - 2.0f * (h + 8.0f) + 8.0f) * 0.5f + 14.0f;
        return { x0 + (float) (i % 8) * (w + 8.0f), y0 + (float) (i / 8) * (h + 8.0f), w, h };
    }
    int pickAt (juce::Point<float> p) const { for (int i = 0; i < kCount; ++i) if (pickBox (i).contains (p)) return i; return -1; }
    void paintPicker (juce::Graphics& g)
    {
        const auto& P = sk::rite::pal();
        g.setColour (juce::Colour (sk::gm::theme().panel).withAlpha (0.94f)); g.fillRect (getLocalBounds().reduced (4));
        g.setColour (P.ink); g.setFont (sk::gm::book (24.0f)); g.drawText (swapId >= 0 && graph.get (swapId) != nullptr ? "Swap " + juce::String (graph.get (swapId)->title()) + " for" : juce::String ("Add an effect"), 0, (int) pickBox (0).getY() - 46, getWidth(), 32, juce::Justification::centred, false);
        for (int i = 0; i < kCount; ++i)
        {
            const auto r = pickBox (i);
            cfl::skin::faceplate (g, r, 40 + i, over == i ? 1.6f : 0.9f);
            cfl::drawModuleArt (g, kEffects[i], r.withTrimmedBottom (28.0f).reduced (10.0f, 6.0f));
            const auto m = cfl::makeModule (kEffects[i]);
            g.setColour (P.ink); g.setFont (sk::gm::book (17.0f)); g.drawText (m->title(), r.withTrimmedTop (r.getHeight() - 28.0f), juce::Justification::centred, false);
        }
    }

    juce::Array<juce::File> saved (int id) const
    {
        if (host.cardFolder == nullptr || graph.get (id) == nullptr) return {};
        auto a = host.cardFolder().getChildFile (graph.get (id)->type()).findChildFiles (juce::File::findFiles, false, "*.card");
        a.sort(); return a;
    }
    void cardMenu (int id, int t)
    {
        juce::PopupMenu menu; menu.setLookAndFeel (&getLookAndFeel());
        menu.addItem (6, "Swap for another effect...", canSwap (id));
        menu.addItem (1, graph.isOff (id) ? "Switch on" : "Switch off");
        menu.addItem (7, soloId == id ? "End solo" : "Solo");
        menu.addSeparator();
        menu.addItem (8, "Dice its settings");
        menu.addItem (9, "Lock: the dice and Roll leave it", true, host.isLocked (id));
        menu.addItem (10, "Back to the usual settings");
        menu.addItem (11, "Save its settings...");
        juce::PopupMenu mine; const auto files = saved (id);
        for (int i = 0; i < files.size(); ++i) mine.addItem (1000 + i, files[i].getFileNameWithoutExtension());
        menu.addSubMenu ("Saved settings", mine, ! files.isEmpty());
        menu.addSeparator();
        menu.addItem (2, graph.isFireproof (id) ? "Let the fire reach it" : "Keep from the fire");
        menu.addItem (3, "Move earlier", chain.serial && t > 0); menu.addItem (4, "Move later", chain.serial && t < (int) chain.ids.size() - 1);
        menu.addItem (5, "Remove", chain.serial);
        juce::Component::SafePointer<RackPanel> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, id, t, files] (int r)
        {
            if (safe == nullptr || r == 0 || safe->graph.get (id) == nullptr) return;
            auto& gr = safe->graph; auto* m = gr.get (id);
            if (r == 6) { safe->openPicker (id); return; }
            if (r == 7) { safe->solo (id); return; }
            if (r == 9) { safe->host.toggleLock (id); safe->repaint(); return; }
            if (r == 11)
            {
                if (safe->host.askName) safe->host.askName ("Save this effect's settings", [safe, id] (juce::String name)
                {
                    const auto file = juce::File::createLegalFileName (name.trim());
                    if (safe == nullptr || file.isEmpty() || safe->graph.get (id) == nullptr) return;
                    const auto folder = safe->host.cardFolder().getChildFile (safe->graph.get (id)->type());
                    if (folder.createDirectory()) folder.getChildFile (file + ".card").replaceWithText (juce::String (safe->graph.cardText (id)));
                });
                return;
            }
            if (r >= 1000) { if (r - 1000 < files.size()) gr.applyCard (id, files[r - 1000].loadFileAsString().toStdString()); }
            else if (r == 1) gr.setOff (id, ! gr.isOff (id));
            else if (r == 2) gr.setFireproof (id, ! gr.isFireproof (id));
            else if (r == 3) cfl::chain::move (gr, id, t - 1);
            else if (r == 4) cfl::chain::move (gr, id, t + 1);
            else if (r == 8) cfl::dice::card (gr, id, safe->nextSeed());
            else if (r == 10) { cfl::Graph::OneStep step (gr); gr.mark(); const auto d = m->params(); for (int k = 0; k < (int) d.size(); ++k) { gr.usualHot (id, k); m->setParam (k, d[(size_t) k].def); } }
            else cfl::chain::remove (gr, id);
            safe->host.edited(); safe->repaint();
        });
    }

    cfl::chain::Chain chain; std::map<int, int> page;
    bool picking = false, moved = false, marked = false;
    int swapId = -1, soloId = -1; std::map<int, bool> wasOff; unsigned seed = 1;
    int over = -1, part = 0, held = -1, heldK = -1, dragId = -1, dropAt = 0; float v0 = 0.0f;
};
