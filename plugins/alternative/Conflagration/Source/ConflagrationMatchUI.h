#pragma once

// The strip under the patch: the match to strike, how long the fire takes, what comes after, and the road the flame runs, with the cards on it.

#include "ConflagrationProcessor.h"
#include "SkRite.h"
#include <random>

class MatchStrip : public juce::Component, public juce::TooltipClient, private juce::Timer
{
public:
    explicit MatchStrip (ConflagrationProcessor& pr) : proc (pr), graph (pr.engineForUi().graph()) { startTimerHz (30); }
    void visibilityChanged() override { if (isVisible()) startTimerHz (30); else stopTimer(); }

    void resized() override
    {
        auto r = getLocalBounds().toFloat().reduced (8.0f, 4.0f);
        matchR = r.removeFromLeft (168.0f); r.removeFromLeft (22.0f);
        auto top = r.removeFromTop (27.0f);
        auto ends = top.removeFromRight (3 * 92.0f + 50.0f); endLabel = ends.removeFromLeft (50.0f);
        for (auto& k : endR) k = ends.removeFromLeft (92.0f).reduced (2.0f, 1.0f);
        lenLabel = top.removeFromLeft (134.0f);
        for (int i = 0; i < cfl::Match::kLengths; ++i) { if (i == 5) { barsLabel = top.removeFromLeft (44.0f); } lenR[i] = top.removeFromLeft (38.0f).reduced (2.0f, 1.0f); }
        secLabel = top.removeFromLeft (70.0f);
        road = r.withTrimmedTop (8.0f);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& P = sk::rite::pal();
        const auto v = view; const bool hot = v.match != cfl::Match::cold;
        const juce::Colour flame (0xffff7a2e), bright (0xffffc27a);
        // ---- the match ----
        const auto m = matchR.reduced (1.0f);
        g.setColour (hot ? flame.withAlpha (0.22f) : over == kMatch ? P.accent.withAlpha (0.16f) : P.panel); g.fillRoundedRectangle (m, 5.0f);
        g.setColour (hot || over == kMatch ? P.accent : P.line); g.drawRoundedRectangle (m, 5.0f, hot ? 1.8f : 1.2f);
        const juce::Point<float> tail (m.getX() + 18.0f, m.getBottom() - 11.0f), head (m.getX() + 45.0f, m.getY() + 27.0f);
        g.setColour (juce::Colour (0xffb08a55)); g.drawLine (tail.x, tail.y, head.x, head.y, 3.4f);
        g.setColour (hot ? juce::Colour (0xff2a1712) : juce::Colour (0xffb0301c)); g.fillEllipse (head.x - 4.6f, head.y - 5.6f, 9.2f, 11.2f);
        if (hot && v.match != cfl::Match::burnt) drawFlame (g, { head.x, head.y + 4.0f }, 9.0f, 25.0f, 0);
        g.setColour (P.ink); g.setFont (sk::rite::cinzel (12.5f).withExtraKerningFactor (0.06f));
        g.drawText (hot ? "PUT IT OUT" : "STRIKE", juce::Rectangle<float> (m.getX() + 62.0f, m.getY() + 10.0f, m.getWidth() - 66.0f, 22.0f), juce::Justification::centredLeft, false);
        g.setColour (P.dim); g.setFont (sk::rite::mono (10.0f, 0.0f));
        g.drawFittedText (caption (v), juce::Rectangle<float> (m.getX() + 62.0f, m.getY() + 32.0f, m.getWidth() - 68.0f, 28.0f).toNearestInt(), juce::Justification::topLeft, 2, 0.85f);
        // ---- how long, and then ----
        const int len = value (cfl::pLength), end = value (cfl::pThen);
        label (g, lenLabel, "Reaches the Out in"); label (g, barsLabel, "bars"); label (g, secLabel, "seconds"); label (g, endLabel, "Then");
        static const char* const ln[] = { "1", "2", "4", "8", "16", "2", "5", "10" };
        for (int i = 0; i < cfl::Match::kLengths; ++i) key (g, lenR[i], ln[i], i == len, over == kLen + i);
        for (int i = 0; i < 3; ++i) key (g, endR[i], cfl::kThenNames[i], i == end, over == kEnd + i);
        // ---- the road ----
        const float x0 = road.getX() + 4.0f, x1 = road.getRight() - 6.0f, y = road.getY() + 13.0f, at = juce::jlimit (0.0f, 1.0f, graph.fire()), xf = x0 + (x1 - x0) * at;
        g.setColour (P.line); g.fillRoundedRectangle (x0, y - 1.5f, x1 - x0, 3.0f, 1.5f);
        if (at > 0.0f)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8a2d16), x0, y, flame, juce::jmax (x0 + 1.0f, xf), y, false)); g.fillRoundedRectangle (x0, y - 2.5f, xf - x0, 5.0f, 2.5f);
            const int n = (int) ((xf - x0) / 17.0f); for (int i = 0; i < n; ++i) drawFlame (g, { x0 + 9.0f + (float) i * 17.0f, y + 2.0f }, 4.0f, 8.0f, i + 3);
            drawFlame (g, { xf, y + 4.0f }, 8.0f, 21.0f, 1);
        }
        g.setFont (sk::rite::cinzel (9.5f)); float free = x0 - 100.0f;
        for (const auto& s : stops)
        {
            const float x = x0 + (x1 - x0) * s.at; const bool lit = at > s.at || (s.at >= 1.0f && at >= 1.0f);
            juce::Path d; d.addPolygon ({ x, y }, 4, lit ? 5.5f : 4.5f); g.setColour (lit ? bright : P.bg); g.fillPath (d); g.setColour (lit ? bright : P.dim); g.strokePath (d, juce::PathStrokeType (1.2f));
            const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), s.name) + 6.0f;
            const float tx = juce::jlimit (x0, x1 - w, x - w * 0.5f);
            if (tx < free) continue;
            g.setColour (lit ? bright : P.dim); g.drawText (s.name, juce::Rectangle<float> (tx, y + 7.0f, w, 14.0f), juce::Justification::centred, false); free = tx + w;
        }
        if (stops.size() < 2) { g.setColour (P.dim); g.drawText ("No card in this patch can burn", juce::Rectangle<float> (x0, y + 7.0f, 300.0f, 14.0f), juce::Justification::centredLeft, false); }
    }

    void mouseMove (const juce::MouseEvent& e) override { const int w = at (e.position); if (w != over) { over = w; setMouseCursor (w >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) return;
        const int w = at (e.position);
        if (w == kMatch) strike();
        else if (w >= kEnd) set (cfl::pThen, (float) (w - kEnd));
        else if (w >= kLen) set (cfl::pLength, (float) (w - kLen));
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override { letGo(); }
    ~MatchStrip() override { if (pressed) set (cfl::pStrike, 0.0f); }

    // A click is a short press of the host's Strike switch (so a host that is recording writes it down); while the match is lit it puts it out.
    void strike()
    {
        if (view.match != cfl::Match::cold) { proc.sendCommand (cfl::Dsp::cmdPutOut); return; }
        if (value (cfl::pStrike) != 0) { proc.sendCommand (cfl::Dsp::cmdStrike); return; }      // held on by the host already
        pressed = true; pressedAt = juce::Time::getMillisecondCounter(); set (cfl::pStrike, 1.0f);
    }

    juce::String getTooltip() override
    {
        const int w = at (getMouseXYRelative().toFloat());
        if (w == kMatch) return cfl::help (cfl::pStrike);
        if (w >= kEnd) return cfl::help (cfl::pThen);
        if (w >= kLen) return cfl::help (cfl::pLength);
        return road.contains (getMouseXYRelative().toFloat()) ? "The road of the fire: every card it reaches goes wild, from your track toward the Out. Right-click a card in the patch to keep the fire off it." : "";
    }

private:
    enum { kMatch = 0, kLen = 10, kEnd = 30 };
    struct Stop { float at; juce::String name; };

    static juce::String caption (const cfl::Dsp::View& v)
    {
        if (v.match == cfl::Match::waiting) return "waits for the next bar line";
        if (v.match == cfl::Match::burning) return v.seconds ? "lands in " + juce::String (juce::jmax (0.0f, v.burnLeft), 1) + " s" : "lands in " + juce::String (juce::jmax (1, (int) std::ceil (v.burnLeft - 0.001f))) + (v.burnLeft > 1.001f ? " bars" : " bar");
        if (v.match == cfl::Match::lit) return "stays lit";
        if (v.match == cfl::Match::burnt) return "burnt out: silent";
        return "the match";
    }
    int at (juce::Point<float> p) const
    {
        if (matchR.contains (p)) return kMatch;
        for (int i = 0; i < cfl::Match::kLengths; ++i) if (lenR[i].contains (p)) return kLen + i;
        for (int i = 0; i < 3; ++i) if (endR[i].contains (p)) return kEnd + i;
        return -1;
    }
    int value (int param) const { return juce::roundToInt (proc.state->getRawParameterValue (cfl::kParams[param].id)->load()); }
    void set (int param, float v)
    {
        auto* p = proc.state->getParameter (cfl::kParams[param].id);
        p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture();
    }
    void letGo() { if (pressed) { if (juce::Time::getMillisecondCounter() - pressedAt < 200u && isTimerRunning()) { release = true; return; } pressed = release = false; set (cfl::pStrike, 0.0f); } }

    void timerCallback() override
    {
        if (release && juce::Time::getMillisecondCounter() - pressedAt >= 200u) { pressed = release = false; set (cfl::pStrike, 0.0f); }     // (long enough for any block to see it)
        const auto was = view; proc.copyView (view);
        if (graph.patchVersion() != version || ++slow >= 15) { slow = 0; version = graph.patchVersion(); readStops(); }
        const float fire = graph.fire();
        if (view.match != was.match || view.match != cfl::Match::cold || fire > 0.0f || fire != shownFire) { ++frame; repaint(); }
        shownFire = fire;
    }
    void readStops()
    {
        std::vector<Stop> s;
        for (int id : graph.ids())
        {
            const double a = graph.catchesAt (id); if (a < 0.0 || graph.get (id) == nullptr) continue;
            const juce::String t (graph.get (id)->title());
            auto same = std::find_if (s.begin(), s.end(), [a] (const Stop& q) { return std::abs (q.at - (float) a) < 0.005f; });
            if (same == s.end()) s.push_back ({ (float) a, t }); else if (! same->name.contains (t)) same->name << ", " << t;
        }
        std::sort (s.begin(), s.end(), [] (const Stop& a, const Stop& b) { return a.at < b.at; });
        s.push_back ({ 1.0f, "Out" });
        const bool changed = s.size() != stops.size() || ! std::equal (s.begin(), s.end(), stops.begin(), [] (const Stop& a, const Stop& b) { return a.at == b.at && a.name == b.name; });
        if (changed) { stops = std::move (s); repaint(); }
    }
    static void label (juce::Graphics& g, juce::Rectangle<float> r, const char* t) { g.setColour (sk::rite::pal().dim); g.setFont (sk::rite::cinzel (10.5f)); g.drawText (t, r.withTrimmedLeft (4.0f), juce::Justification::centredLeft, false); }
    static void key (juce::Graphics& g, juce::Rectangle<float> r, const char* t, bool on, bool hover)
    {
        const auto& P = sk::rite::pal();
        g.setColour (on ? P.accent.withAlpha (0.30f) : hover ? P.accent.withAlpha (0.14f) : P.panel); g.fillRoundedRectangle (r, 3.5f);
        g.setColour (on || hover ? P.accent : P.line); g.drawRoundedRectangle (r, 3.5f, on ? 1.6f : 1.0f);
        g.setColour (on || hover ? P.ink : P.dim); g.setFont (sk::rite::cinzel (10.5f)); g.drawFittedText (t, r.toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
    // one tongue of flame standing on `foot`, moving with the frame
    void drawFlame (juce::Graphics& g, juce::Point<float> foot, float w, float h, int which) const
    {
        const float t = (float) frame * 0.31f + (float) which * 1.7f, sway = std::sin (t) * w * 0.35f, tall = h * (0.82f + 0.18f * std::sin (t * 1.7f + (float) which));
        for (int layer = 0; layer < 2; ++layer)
        {
            const float k = layer == 0 ? 1.0f : 0.52f, hw = w * 0.5f * k * 1.3f, hh = tall * k;
            juce::Path p; p.startNewSubPath (foot.x, foot.y);
            p.cubicTo (foot.x - hw * 1.5f, foot.y - hh * 0.10f, foot.x - hw * 0.7f, foot.y - hh * 0.55f, foot.x + sway * k, foot.y - hh);
            p.cubicTo (foot.x + hw * 0.5f, foot.y - hh * 0.6f, foot.x + hw * 1.6f, foot.y - hh * 0.2f, foot.x, foot.y); p.closeSubPath();
            g.setColour (layer == 0 ? juce::Colour (0xffff6a24).withAlpha (0.88f) : juce::Colour (0xffffd68a)); g.fillPath (p);
        }
    }

    ConflagrationProcessor& proc; cfl::Graph& graph; cfl::Dsp::View view;
    juce::Rectangle<float> matchR, lenLabel, barsLabel, secLabel, endLabel, road, lenR[cfl::Match::kLengths], endR[3];
    std::vector<Stop> stops; int over = -1, version = -1, slow = 0, frame = 0; float shownFire = 0.0f;
    bool pressed = false, release = false; juce::uint32 pressedAt = 0;
};
