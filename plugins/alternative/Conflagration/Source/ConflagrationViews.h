#pragma once

// Two other ways to look at a patch, over the canvas. Timing: a lane for every card that burns, to set when it starts and when it is fully
// hot. Simple: no cables, just the fire and up to three dials a card.

#include "ConflagrationGraph.h"
#include "SkRite.h"
#include <algorithm>
#include <functional>
#include <vector>

// what both views need from the window
struct ViewHost
{
    std::function<bool()> kindling;
    std::function<void (int id, int k, juce::Point<int>)> dialMenu;
    std::function<void()> edited;                         // the fire's places or times changed
    std::function<void()> close;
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
    static juce::Colour ember() { return juce::Colour (0xffff7a2e).withAlpha (kEmberA); }
    juce::Rectangle<int> closeRect() const { return { getWidth() - 146, 14, 128, 28 }; }
    void frame (juce::Graphics& g, const char* title, const char* words)
    {
        const auto& P = sk::rite::pal();
        sk::gm::panel (g, getLocalBounds().toFloat().reduced (2.0f), 12.0f, juce::Colour (sk::gm::theme().panel), 0.66f, 0.2f, {}, false);
        g.setColour (P.ink); g.setFont (sk::gm::book (24.0f)); g.drawText (title, 22, 12, 220, 30, juce::Justification::centredLeft, false);
        g.setColour (P.dim); g.setFont (sk::gm::italic (15.0f)); g.drawText (words, 230, 14, getWidth() - 400, 28, juce::Justification::centredLeft, true);
        const auto r = closeRect().toFloat(); sk::gm::key (g, r, false, false); g.setColour (sk::gm::keyInk (false)); g.setFont (sk::gm::book (15.0f)); g.drawText ("Back to the patch", r, juce::Justification::centred, false);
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
class SimplePanel : public ViewPanel
{
public:
    using ViewPanel::ViewPanel;
    void paint (juce::Graphics& g) override
    {
        const auto& P = sk::rite::pal();
        frame (g, "Simple", host.kindling() ? "Kindle is lit: drag a dial to set where the fire takes it." : "The cards the fire reaches, without the cables. Right-click a dial for the fire.");
        const float fire = juce::jlimit (0.0f, 1.0f, graph.fire());
        g.setColour (fire > 0.0f ? ember() : P.dim); g.setFont (sk::gm::book (40.0f)); g.drawText (juce::String (juce::roundToInt (fire * 100.0f)) + " %", 0, 44, getWidth(), 46, juce::Justification::centred, false);
        const auto ids = burning();
        const int cols = columns(); contentH = 100 + ((int) ids.size() + cols - 1) / juce::jmax (1, cols) * (kTileH + 12);
        if (ids.empty()) { g.setColour (P.dim); g.setFont (sk::gm::italic (19.0f)); g.drawText ("Nothing in this patch burns yet.", getLocalBounds(), juce::Justification::centred, false); return; }
        juce::Graphics::ScopedSaveState clip (g); g.reduceClipRegion (0, 96, getWidth(), getHeight() - 104);
        for (int i = 0; i < (int) ids.size(); ++i)
        {
            const int id = ids[(size_t) i]; auto* m = graph.get (id); const auto r = tile (i, (int) ids.size());
            const float heat = graph.heatOf (id);
            sk::gm::panel (g, r, 10.0f, sk::rite::pal().panel, 0.7f, 0.18f, juce::Colour());
            if (heat > 0.01f) { g.setColour (ember().withAlpha (0.25f + 0.7f * heat)); g.strokePath (sk::gm::cut (r.reduced (1.0f), 10.0f), juce::PathStrokeType (2.0f)); }
            g.setColour (P.ink); g.setFont (sk::gm::book (19.0f)); g.drawText (m->title(), r.withHeight (30.0f).reduced (12.0f, 0.0f).translated (0.0f, 4.0f), juce::Justification::centredLeft, true);
            const auto pd = m->params(); const auto ks = dials (id);
            for (int j = 0; j < (int) ks.size(); ++j)
            {
                const int k = ks[(size_t) j]; const auto c = dialAt (r, j, (int) ks.size());
                const float v = m->base (k), now = m->param (k), to = m->hotShown (k), from = -sk::rite::kPi * 0.75f, span = sk::rite::kPi * 1.5f;
                sk::rite::arc (g, c, 20.0f, from, from + span, P.line.withAlpha (0.8f), 2.0f);
                sk::rite::arc (g, c, 20.0f, from, from + span * v, P.accent, 3.0f);
                if (to >= 0.0f) { sk::rite::arc (g, c, 25.0f, from + span * std::min (v, to), from + span * std::max (v, to), ember(), 3.0f); sk::gm::diamond (g, sk::rite::onCircle (c, 25.0f, from + span * to), 4.0f, juce::Colour (0xffffe6b4)); }
                sk::gm::diamond (g, sk::rite::onCircle (c, 20.0f, from + span * now), 4.0f, P.ink);
                const float shown = host.kindling() && held == id && heldK == k && to >= 0.0f ? to : v;
                const auto t = m->valueText (k, shown);
                const juce::String val = pd[(size_t) k].names != nullptr ? juce::String (pd[(size_t) k].names[cfl::stepOf (shown, pd[(size_t) k].nNames)]) : t.empty() ? juce::String (juce::roundToInt (shown * 100.0f)) + "%" : juce::String (t);
                g.setColour (P.ink); g.setFont (sk::gm::book (12.5f)); g.drawFittedText (val, juce::Rectangle<float> (c.x - 16.0f, c.y - 8.0f, 32.0f, 16.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
                g.setFont (sk::gm::book (14.0f)); g.drawText (pd[(size_t) k].name, juce::Rectangle<float> (c.x - 34.0f, c.y + 28.0f, 68.0f, 16.0f), juce::Justification::centred, true);
            }
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        held = -1;
        if (closeRect().contains (e.getPosition())) { host.close(); return; }
        int id, k;
        if (! hit (e.position, id, k)) return;
        if (e.mods.isPopupMenu()) { host.dialMenu (id, k, e.getScreenPosition()); return; }
        auto* m = graph.get (id); const auto pd = m->params();
        const bool two = pd[(size_t) k].names != nullptr && pd[(size_t) k].nNames == 2;
        if (two)
        {
            if (host.kindling()) { if (graph.hotPlace (id, k) >= 0.0f) graph.usualHot (id, k); else graph.setHotPlace (id, k, m->base (k) > 0.5f ? 0.25f : 0.75f); host.edited(); }
            else { graph.mark(); m->setParam (k, m->base (k) > 0.5f ? 0.25f : 0.75f); }
            repaint(); return;
        }
        held = id; heldK = k; v0 = host.kindling() && m->hotShown (k) >= 0.0f ? m->hotShown (k) : m->base (k); marked = false;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        auto* m = graph.get (held); if (m == nullptr || e.getDistanceFromDragStart() < 3) return;
        const auto pd = m->params();
        float v = juce::jlimit (0.0f, 1.0f, v0 - (float) e.getDistanceFromDragStartY() / 150.0f);
        if (pd[(size_t) heldK].names != nullptr) { const int n = pd[(size_t) heldK].nNames; v = cfl::stepValue (cfl::stepOf (v, n), n); }
        if (host.kindling()) graph.setHotPlace (held, heldK, v); else { if (! marked) { graph.mark(); marked = true; } m->setParam (heldK, v); }
        repaint();
    }
    void mouseUp (const juce::MouseEvent& e) override { if (held >= 0 && host.kindling() && e.getDistanceFromDragStart() >= 3) host.edited(); held = -1; }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        int id, k; if (! hit (e.position, id, k)) return;
        if (host.kindling()) { graph.usualHot (id, k); host.edited(); } else { graph.mark(); graph.get (id)->setParam (k, graph.get (id)->params()[(size_t) k].def); }
        repaint();
    }

private:
    static constexpr int kTileW = 232, kTileH = 128;
    int columns() const { return juce::jmax (1, (getWidth() - 24) / (kTileW + 12)); }
    juce::Rectangle<float> tile (int i, int n) const
    {
        const int cols = columns(), inRow = juce::jmin (cols, n - (i / cols) * cols);
        const float x0 = ((float) getWidth() - (float) (inRow * (kTileW + 12) - 12)) * 0.5f;
        return { x0 + (float) ((i % cols) * (kTileW + 12)), 104.0f + (float) ((i / cols) * (kTileH + 12) - scroll), (float) kTileW, (float) kTileH };
    }
    static juce::Point<float> dialAt (juce::Rectangle<float> r, int j, int n) { return { r.getX() + r.getWidth() * ((float) j + 0.5f) / (float) n, r.getY() + 66.0f }; }
    // up to three dials: the ones the fire moves first, then the first of the card
    std::vector<int> dials (int id) const
    {
        auto* m = graph.get (id); std::vector<int> ks; const int n = m->paramCount();
        for (int k = 0; k < n && ks.size() < 3; ++k) if (m->hotOf (k) >= 0.0f) ks.push_back (k);
        for (int k = 0; k < n && ks.size() < 3; ++k) if (std::find (ks.begin(), ks.end(), k) == ks.end()) ks.push_back (k);
        std::sort (ks.begin(), ks.end());
        return ks;
    }
    bool hit (juce::Point<float> p, int& id, int& k) const
    {
        const auto ids = burning();
        for (int i = 0; i < (int) ids.size(); ++i)
        {
            const auto r = tile (i, (int) ids.size()); const auto ks = dials (ids[(size_t) i]);
            for (int j = 0; j < (int) ks.size(); ++j) if (dialAt (r, j, (int) ks.size()).getDistanceFrom (p) < 28.0f) { id = ids[(size_t) i]; k = ks[(size_t) j]; return true; }
        }
        return false;
    }
    int held = -1, heldK = -1; float v0 = 0.0f; bool marked = false;
};
