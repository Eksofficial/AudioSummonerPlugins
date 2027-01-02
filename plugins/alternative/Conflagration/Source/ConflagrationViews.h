#pragma once

// Two other ways to look at a patch, over the canvas. Timing: a lane for every card that burns, to set when it starts and when it is fully
// hot. Rack: no cables, the fire as one dial and the cards in a grid (what the window opens on).

#include "ConflagrationChain.h"
#include "ConflagrationDocs.h"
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
    static juce::Colour ember() { return juce::Colour (0xffff7a2e).withAlpha (kEmberA); }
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
    void visibilityChanged() override { picking = false; ViewPanel::visibilityChanged(); }
    void openPicker() { picking = true; setWantsKeyboardFocus (true); if (isShowing()) grabKeyboardFocus(); repaint(); }

    void paint (juce::Graphics& g) override
    {
        const auto& P = sk::rite::pal();
        chain = line();
        const int n = (int) chain.ids.size(), cells = juce::jmax (8, (n + 2 + 3) / 4 * 4);
        contentH = (cells / 4) * (cellH() + kGap) - 44;
        for (int t = 0; t < cells; ++t)
        {
            const auto r = cell (t);
            if (r.getBottom() < 0.0f || r.getY() > (float) getHeight()) continue;
            if (t == 0) paintMacro (g, r);
            else if (t <= n) paintCard (g, r, chain.ids[(size_t) (t - 1)]);
            else
            {
                sk::gm::panel (g, r, 10.0f, juce::Colour (sk::gm::theme().panel), 0.35f, 0.1f, juce::Colour());
                if (t == n + 1)
                {
                    g.setColour (over == kPlus ? P.ink : P.dim); g.setFont (sk::gm::book (54.0f)); g.drawText ("+", r.translated (0.0f, -14.0f), juce::Justification::centred, false);
                    g.setFont (sk::gm::italic (17.0f)); g.drawText ("Add an effect", r.translated (0.0f, 34.0f), juce::Justification::centred, false);
                }
            }
        }
        if (! chain.serial && n > 0) { g.setColour (P.dim); g.setFont (sk::gm::italic (13.0f)); g.drawText ("This patch branches: reorder and remove it in the patch view.", 12, getHeight() - 17, getWidth() - 24, 15, juce::Justification::centredRight, false); }
        if (dragId >= 0 && moved)
        {
            g.setColour (ember()); const auto r = cell (1 + dropAt); g.strokePath (sk::gm::cut (r.reduced (1.0f), 10.0f), juce::PathStrokeType (2.5f));
        }
        if (picking) paintPicker (g);
    }

    void mouseMove (const juce::MouseEvent& e) override { const int w = picking ? pickAt (e.position) : plusHit (e.position) ? kPlus : -1; if (w != over) { over = w; repaint(); } }

    void mouseDown (const juce::MouseEvent& e) override
    {
        part = 0; held = -1; dragId = -1; moved = false;
        chain = line();
        if (picking)
        {
            const int i = pickAt (e.position); picking = false; over = -1;
            if (i >= 0) { if (cfl::chain::insert (graph, kEffects[i], (int) chain.ids.size()) >= 0) host.edited(); }
            repaint(); return;
        }
        if (plusHit (e.position)) { openPicker(); return; }
        if (macroHit (e.position)) { part = kFire; v0 = host.fireValue(); host.fireGesture (true); return; }
        const int t = cardAt (e.position); if (t < 0) return;
        const int id = chain.ids[(size_t) t]; const auto r = cell (t + 1); auto* m = graph.get (id);
        if (powerBox (r).contains (e.position)) { graph.setOff (id, ! graph.isOff (id)); host.edited(); repaint(); return; }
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
        if (dragId >= 0 && moved && cfl::chain::move (graph, dragId, dropAt)) host.edited();
        part = 0; held = -1; dragId = -1; moved = false; repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (macroHit (e.position)) { host.fireGesture (true); host.setFireValue (0.0f); host.fireGesture (false); repaint(); return; }
        const int t = cardAt (e.position); if (t < 0) return;
        const int id = chain.ids[(size_t) t]; int k; bool ring;
        if (! dialHit (e.position, cell (t + 1), id, k, ring)) return;
        if (ring) { graph.usualHot (id, k); host.edited(); } else { graph.mark(); graph.get (id)->setParam (k, graph.get (id)->params()[(size_t) k].def); }
        repaint();
    }

    bool keyPressed (const juce::KeyPress& k) override { if (picking && k == juce::KeyPress::escapeKey) { picking = false; repaint(); return true; } return false; }

    juce::String getTooltip() override
    {
        if (dragId >= 0 || part != 0) return {};
        const auto p = getMouseXYRelative().toFloat();
        if (picking) { const int i = pickAt (p); return i >= 0 ? juce::String (cfl::blurbOf (kEffects[i])) : juce::String(); }
        if (macroHit (p)) return "The fire. Drag it up and every dial travels toward its ring.";
        const auto c = line(); const int t = cardAt (p);
        if (t < 0 || t >= (int) c.ids.size()) return {};
        const int id = c.ids[(size_t) t]; int k; bool ring;
        if (dialHit (p, cell (t + 1), id, k, ring))
            return juce::String (cfl::paramHelp (graph.get (id)->type(), k)) + (ring ? "\nRing: drag to set where the fire takes it. Double-click: the usual place." : "\nMiddle: the dial as you play it. Outer ring: where the fire takes it.");
        return juce::String (cfl::blurbOf (graph.get (id)->type()));
    }

private:
    static constexpr int kGap = 10, kHeadH = 38, kPlus = 100, kDial = 1, kRing = 2, kFire = 3, kCount = 14;
    static inline const char* const kEffects[kCount] = { "filter", "drive", "scorch", "altar", "scythe", "pitch", "echo", "canticle", "mimic", "reverb", "crypt", "labyrinth", "seize", "gutter" };

    int cellH() const { return juce::jmax (220, (getHeight() - 20 - kGap) / 2); }
    juce::Rectangle<float> cell (int t) const
    {
        const float w = (float) (getWidth() - 5 * kGap) / 4.0f;
        return { (float) kGap + (float) (t % 4) * (w + (float) kGap), (float) (kGap + (t / 4) * (cellH() + kGap) - scroll), w, (float) cellH() };
    }
    static juce::Rectangle<float> powerBox (juce::Rectangle<float> r) { return { r.getX() + 8.0f, r.getY() + 8.0f, 24.0f, 24.0f }; }
    static juce::Rectangle<float> closeBox (juce::Rectangle<float> r) { return { r.getRight() - 32.0f, r.getY() + 8.0f, 24.0f, 24.0f }; }
    static juce::Rectangle<float> pageBox (juce::Rectangle<float> r) { return { r.getRight() - 84.0f, r.getY() + 8.0f, 48.0f, 24.0f }; }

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
    juce::Point<float> macroCentre (juce::Rectangle<float> r) const { return { r.getCentreX(), r.getCentreY() + 12.0f }; }
    float macroR (juce::Rectangle<float> r) const { return juce::jmin (r.getWidth(), r.getHeight() - 60.0f) * 0.36f; }
    bool macroHit (juce::Point<float> p) const { const auto r = cell (0); return macroCentre (r).getDistanceFrom (p) < macroR (r) + 20.0f; }

    void paintMacro (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const auto& P = sk::rite::pal();
        sk::gm::panel (g, r, 10.0f, sk::rite::pal().panel, 0.8f, 0.2f, juce::Colour());
        g.setColour (P.ink); g.setFont (sk::gm::book (21.0f)); g.drawText ("Fire", r.withHeight ((float) kHeadH).reduced (12.0f, 0.0f), juce::Justification::centred, false);
        const auto c = macroCentre (r); const float rad = macroR (r), fire = juce::jlimit (0.0f, 1.0f, graph.fire()), from = -sk::rite::kPi * 0.75f, span = sk::rite::kPi * 1.5f;
        sk::rite::arc (g, c, rad, from, from + span, P.line.withAlpha (0.8f), 6.0f);
        if (fire > 0.0f) { sk::rite::arc (g, c, rad, from, from + span * fire, ember(), 8.0f); sk::rite::glow (g, c, rad * 0.7f, P.glow, 0.25f + 0.5f * fire); }
        sk::gm::diamond (g, sk::rite::onCircle (c, rad, from + span * fire), 9.0f, juce::Colour (0xffffe6b4));
        g.setColour (P.ink); g.setFont (sk::gm::book (38.0f)); g.drawText (juce::String (juce::roundToInt (fire * 100.0f)) + " %", juce::Rectangle<float> (c.x - rad, c.y - 24.0f, rad * 2.0f, 48.0f), juce::Justification::centred, false);
    }

    void paintCard (juce::Graphics& g, juce::Rectangle<float> r, int id)
    {
        const auto& P = sk::rite::pal();
        auto* m = graph.get (id); const bool off = graph.isOff (id), proof = graph.isFireproof (id); const float heat = graph.heatOf (id);
        sk::gm::panel (g, r, 10.0f, sk::rite::pal().panel, 0.8f, 0.2f, juce::Colour());
        if (heat > 0.01f && ! off) { g.setColour (ember().withAlpha (0.25f + 0.7f * heat)); g.strokePath (sk::gm::cut (r.reduced (1.0f), 10.0f), juce::PathStrokeType (2.0f)); }
        const auto pb = powerBox (r).reduced (5.0f);
        g.setColour (off ? P.dim.withAlpha (0.5f) : ember()); if (off) g.drawEllipse (pb, 1.6f); else g.fillEllipse (pb);
        g.setColour (off ? P.dim : P.ink); g.setFont (sk::gm::book (21.0f)); g.drawText (m->title(), juce::Rectangle<float> (r.getX() + 38.0f, r.getY() + 6.0f, r.getWidth() - 130.0f, 28.0f), juce::Justification::centredLeft, true);
        if (const auto by = movers (id); by.isNotEmpty() || proof) { g.setColour (P.dim); g.setFont (sk::gm::italic (12.0f)); g.drawText (by.isNotEmpty() ? "moved by " + by : juce::String ("kept from the fire"), juce::Rectangle<float> (r.getX() + 38.0f, r.getBottom() - 18.0f, r.getWidth() - 76.0f, 14.0f), juce::Justification::centred, false); }
        g.setColour (P.dim); g.setFont (sk::gm::book (14.0f));
        if (pages (id) > 1) g.drawText (juce::String (pageOf (id) + 1) + " of " + juce::String (pages (id)) + " \xc2\xbb", pageBox (r), juce::Justification::centred, false);
        if (chain.serial) { g.setFont (sk::gm::book (19.0f)); g.drawText (juce::String::fromUTF8 ("\xc3\x97"), closeBox (r), juce::Justification::centred, false); }
        g.setColour (sk::gm::gold (0.25f)); g.fillRect (r.getX() + 10.0f, r.getY() + (float) kHeadH - 1.0f, r.getWidth() - 20.0f, 1.0f);

        const auto pd = m->params(); const auto ks = shown (id);
        const float a = off ? 0.4f : 1.0f, from = -sk::rite::kPi * 0.75f, span = sk::rite::kPi * 1.5f;
        for (int j = 0; j < (int) ks.size(); ++j)
        {
            const int k = ks[(size_t) j]; const auto c = dialAt (r, j, (int) ks.size());
            const float v = m->base (k), now = m->param (k), to = m->hotShown (k);
            g.setColour (juce::Colour (sk::gm::screenTheme().well)); g.fillEllipse (c.x - 24.0f, c.y - 24.0f, 48.0f, 48.0f);
            sk::rite::arc (g, c, 27.0f, from, from + span, P.line.withAlpha (0.8f * a), 2.0f);
            sk::rite::arc (g, c, 27.0f, from, from + span * v, P.accent.withAlpha (a), 3.5f);
            sk::rite::arc (g, c, 36.0f, from, from + span, P.line.withAlpha (0.28f * a), 2.0f);
            if (to >= 0.0f) { sk::rite::arc (g, c, 36.0f, from + span * std::min (v, to), from + span * std::max (v, to), ember().withAlpha (a), 4.0f); sk::gm::diamond (g, sk::rite::onCircle (c, 36.0f, from + span * to), 5.0f, juce::Colour (0xffffe6b4).withAlpha (a)); }
            sk::gm::diamond (g, sk::rite::onCircle (c, 27.0f, from + span * now), 4.5f, P.ink.withAlpha (a));
            const float value = part == kRing && held == id && heldK == k && to >= 0.0f ? to : v;
            const auto text = m->valueText (k, value);
            const juce::String val = pd[(size_t) k].names != nullptr ? juce::String (pd[(size_t) k].names[cfl::stepOf (value, pd[(size_t) k].nNames)]) : text.empty() ? juce::String (juce::roundToInt (value * 100.0f)) + "%" : juce::String (text);
            g.setColour (P.ink.withAlpha (a)); g.setFont (sk::gm::book (13.5f)); g.drawFittedText (val, juce::Rectangle<float> (c.x - 21.0f, c.y - 9.0f, 42.0f, 18.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
            g.setFont (sk::gm::book (14.5f)); g.drawText (pd[(size_t) k].name, juce::Rectangle<float> (c.x - 55.0f, c.y + 36.0f, 110.0f, 17.0f), juce::Justification::centred, true);
        }
    }

    juce::Rectangle<float> pickBox (int i) const
    {
        const float w = 148.0f, h = 104.0f, x0 = ((float) getWidth() - 7.0f * (w + 8.0f) + 8.0f) * 0.5f, y0 = ((float) getHeight() - 2.0f * (h + 8.0f) + 8.0f) * 0.5f + 14.0f;
        return { x0 + (float) (i % 7) * (w + 8.0f), y0 + (float) (i / 7) * (h + 8.0f), w, h };
    }
    int pickAt (juce::Point<float> p) const { for (int i = 0; i < kCount; ++i) if (pickBox (i).contains (p)) return i; return -1; }
    void paintPicker (juce::Graphics& g)
    {
        const auto& P = sk::rite::pal();
        g.setColour (juce::Colour (sk::gm::theme().panel).withAlpha (0.94f)); g.fillRect (getLocalBounds().reduced (4));
        g.setColour (P.ink); g.setFont (sk::gm::book (24.0f)); g.drawText ("Add an effect", 0, (int) pickBox (0).getY() - 46, getWidth(), 32, juce::Justification::centred, false);
        for (int i = 0; i < kCount; ++i)
        {
            const auto r = pickBox (i);
            sk::gm::panel (g, r, 8.0f, sk::rite::pal().panel, 0.85f, over == i ? 0.45f : 0.18f, juce::Colour());
            cfl::drawModuleArt (g, kEffects[i], r.withTrimmedBottom (28.0f).reduced (10.0f, 6.0f));
            const auto m = cfl::makeModule (kEffects[i]);
            g.setColour (P.ink); g.setFont (sk::gm::book (17.0f)); g.drawText (m->title(), r.withTrimmedTop (r.getHeight() - 28.0f), juce::Justification::centred, false);
        }
    }

    void cardMenu (int id, int t)
    {
        juce::PopupMenu menu; menu.setLookAndFeel (&getLookAndFeel());
        menu.addItem (1, graph.isOff (id) ? "Switch on" : "Switch off");
        menu.addItem (2, graph.isFireproof (id) ? "Let the fire reach it" : "Keep from the fire");
        menu.addItem (3, "Move earlier", chain.serial && t > 0); menu.addItem (4, "Move later", chain.serial && t < (int) chain.ids.size() - 1);
        menu.addItem (5, "Remove", chain.serial);
        juce::Component::SafePointer<RackPanel> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, id, t] (int r)
        {
            if (safe == nullptr || r == 0 || safe->graph.get (id) == nullptr) return;
            auto& gr = safe->graph;
            if (r == 1) gr.setOff (id, ! gr.isOff (id));
            else if (r == 2) gr.setFireproof (id, ! gr.isFireproof (id));
            else if (r == 3) cfl::chain::move (gr, id, t - 1);
            else if (r == 4) cfl::chain::move (gr, id, t + 1);
            else cfl::chain::remove (gr, id);
            safe->host.edited(); safe->repaint();
        });
    }

    cfl::chain::Chain chain; std::map<int, int> page;
    bool picking = false, moved = false, marked = false;
    int over = -1, part = 0, held = -1, heldK = -1, dragId = -1, dropAt = 0; float v0 = 0.0f;
};
