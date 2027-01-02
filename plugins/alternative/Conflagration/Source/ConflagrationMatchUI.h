#pragma once

// The strip under the patch: the match to strike, how long the fire takes, what comes after, and the road the flame runs, with the cards on it.

#include "ConflagrationProcessor.h"
#include "SkRite.h"
#include "ConflagrationFlame.h"

class MatchStrip : public juce::Component, public juce::TooltipClient, private juce::Timer
{
public:
    explicit MatchStrip (ConflagrationProcessor& pr) : proc (pr), graph (pr.engineForUi().graph()), fire (pr, cfl::pFire, "Fire"), mix (pr, cfl::pMix, "Mix")
    {
        fire.gmR = 33.0f; mix.gmR = 28.5f;
        for (auto* n : { &fire, &mix }) { n->gmNumber = true; n->gmCy = 50.0f; n->gmLabelY = 103.0f; addAndMakeVisible (*n); }
        startTimerHz (30);
    }
    std::function<juce::String()> note;                              // the line under the road while nothing burns
    std::function<void (int)> showView; std::function<int()> viewNow;   // 1: Timing, 2: Simple
    void visibilityChanged() override { if (isVisible()) startTimerHz (30); else stopTimer(); }

    void resized() override
    {
        matchR = { 16.0f, 15.0f, 168.0f, 96.0f };
        float x = 208.0f; const float y = 13.0f, h = 27.0f;
        lenLabel = { x, y, 176.0f, h }; x += 178.0f;
        for (int i = 0; i < cfl::Match::kLengths; ++i) { if (i == 5) { barsLabel = { x + 2.0f, y, 42.0f, h }; x += 58.0f; } lenR[i] = { x, y, 44.0f, h }; x += 49.0f; }
        secLabel = { x + 2.0f, y, 70.0f, h };
        road = { 208.0f, 48.0f, 716.0f, 66.0f };
        endLabel = { 962.0f, 8.0f, 110.0f, 20.0f };
        startLabel = { 208.0f, 121.0f, 60.0f, 26.0f };
        viewR[0] = { 960.0f, 124.0f, 112.0f, 26.0f }; viewR[1] = { 1104.0f, 124.0f, 190.0f, 26.0f };
        { float wx = 268.0f; const float ww[kWays] = { 92.0f, 80.0f, 108.0f, 118.0f, 72.0f, 116.0f }; for (int i = 0; i < kWays; ++i) { wayR[i] = { wx, 121.0f, ww[i], 26.0f }; wx += ww[i] + (i == 1 ? 24.0f : 7.0f); } }
        for (int i = 0; i < 3; ++i) endR[i] = { 960.0f, 30.0f + (float) i * 28.5f, 112.0f, 26.0f };
        fire.setBounds (1100, 2, 100, 120); mix.setBounds (1212, 2, 92, 120);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& P = sk::rite::pal(); const auto& T = sk::gm::theme();
        const auto v = view; const bool hot = v.match != cfl::Match::cold;
        const float at = juce::jlimit (0.0f, 1.0f, graph.fire());
        const juce::Colour ember (0xffff6a24), hotInk = sk::gm::day() ? P.accent : juce::Colour (0xffffc27a);
        sk::gm::panel (g, getLocalBounds().toFloat().reduced (2.0f), 12.0f, juce::Colour (T.panel), 0.66f, 0.2f, hot || at > 0.0f ? ember : juce::Colour(), false);
        // ---- the match: a paper key when there is something to put out
        sk::gm::key (g, matchR, hot, over == kMatch);
        const juce::Point<float> tail (matchR.getX() + 22.0f, matchR.getBottom() - 14.0f), head (matchR.getX() + 50.0f, matchR.getY() + 36.0f);
        g.setColour (juce::Colour (hot ? 0xff8a6a3c : 0xffb08a55)); g.drawLine (tail.x, tail.y, head.x, head.y, 4.0f);
        g.setColour (hot ? juce::Colour (0xff2a1712) : juce::Colour (0xffb0301c)); g.fillEllipse (head.x - 5.2f, head.y - 6.2f, 10.4f, 12.4f);
        if (hot && v.match != cfl::Match::burnt) { sk::rite::glow (g, head.translated (0.0f, -8.0f), 26.0f, ember, 0.55f); drawFlame (g, { head.x, head.y + 6.0f }, 11.0f, 34.0f); }
        const auto keyInk = sk::gm::keyInk (hot);
        g.setColour (keyInk); g.setFont (sk::gm::book (24.0f));
        g.drawText (hot ? "Put out" : "Strike", juce::Rectangle<float> (matchR.getX() + 72.0f, matchR.getY() + 22.0f, matchR.getWidth() - 78.0f, 28.0f), juce::Justification::centredLeft, false);
        g.setColour (keyInk.withAlpha (0.8f)); g.setFont (sk::gm::italic (15.0f));
        g.drawText (hot ? "the fire" : "the match", juce::Rectangle<float> (matchR.getX() + 73.0f, matchR.getY() + 48.0f, matchR.getWidth() - 78.0f, 20.0f), juce::Justification::centredLeft, false);
        // ---- how long, and then
        const int len = value (cfl::pLength), end = value (cfl::pThen);
        label (g, lenLabel, "The fire reaches the Out in"); label (g, barsLabel, "bars"); label (g, secLabel, "seconds"); label (g, endLabel, "Then");
        static const char* const ln[] = { "1", "2", "4", "8", "16", "2", "5", "10" };
        for (int i = 0; i < cfl::Match::kLengths; ++i) key (g, lenR[i], ln[i], i == len, over == kLen + i);
        for (int i = 0; i < 3; ++i) key (g, endR[i], cfl::kThenNames[i], i == end, over == kEnd + i);
        for (float x : { 943.0f, 1088.0f }) { g.setColour (sk::gm::gold (0.3f)); g.fillRect (x, 14.0f, 1.0f, (float) getHeight() - 28.0f); }
        label (g, startLabel, "Start");
        static const char* const wn[kWays] = { "On the bar", "At once", "Hold to burn", "There and back", "Repeat", "Tails ring out" };
        for (int i = 0; i < kWays; ++i) key (g, wayR[i], wn[i], wayOn (i), over == kWay + i);
        for (int i = 0; i < 2; ++i) key (g, viewR[i], i == 0 ? "Timing" : viewNow && viewNow() == 2 ? "Patch view" : "Rack view", i == 0 && viewNow && viewNow() == 1, over == kView + i);
        // ---- the road
        const float x0 = road.getX() + 6.0f, x1 = road.getRight() - 6.0f, y = road.getY() + 14.0f, xf = x0 + (x1 - x0) * at;
        const auto groove = juce::Rectangle<float> (x0 - 5.0f, y - 7.0f, x1 - x0 + 10.0f, 14.0f);
        g.setColour (juce::Colour (sk::gm::screenTheme().well)); g.fillPath (sk::gm::cut (groove, 4.0f));
        g.setColour (sk::gm::gold (0.5f)); g.strokePath (sk::gm::cut (groove, 4.0f), juce::PathStrokeType (1.0f));
        if (at > 0.0f)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff7a2412), x0, y, ember, juce::jmax (x0 + 1.0f, xf), y, false)); g.fillRect (x0 - 2.0f, y - 5.0f, xf - x0 + 2.0f, 10.0f);
            if (xf - x0 > 8.0f) cfl::FlameSheet::get().draw (g, { x0 - 2.0f, y - 13.0f, xf - x0 + 2.0f, 18.0f }, 2, 0.95f);
            sk::rite::glow (g, { xf, y }, 24.0f, ember, 0.95f); sk::rite::glow (g, { xf, y }, 11.0f, juce::Colour (0xffffe6b4), 1.0f);
        }
        g.setFont (sk::gm::book (15.0f)); float free = x0 - 100.0f;
        for (const auto& s : stops)
        {
            const float x = x0 + (x1 - x0) * s.at; const bool lit = at > s.at || (s.at >= 1.0f && at >= 1.0f);
            sk::gm::diamond (g, { x, y }, 5.5f, lit ? juce::Colour (0xffffe6b4) : juce::Colour (sk::gm::screenTheme().dim));
            const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), s.name) + 8.0f, tx = juce::jlimit (x0 - 5.0f, x1 + 5.0f - w, x - w * 0.5f);
            if (tx < free) continue;
            g.setColour (lit ? hotInk : P.ink); g.drawText (s.name, juce::Rectangle<float> (tx, y + 9.0f, w, 18.0f), juce::Justification::centred, false); free = tx + w;
        }
        g.setColour (P.dim); g.setFont (sk::gm::italic (14.0f));
        const juce::String line = hot ? caption (v) : note ? sk::gm::tidy (note()) : juce::String();
        g.drawFittedText (line, juce::Rectangle<float> (x0 - 4.0f, y + 29.0f, x1 - x0 + 8.0f, 18.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
    }

    void paintOverChildren (juce::Graphics& g) override              // the match's own climb: an arc outside the Fire dial
    {
        const float at = juce::jlimit (0.0f, 1.0f, graph.fire()), set = proc.getParam (cfl::pFire) * 0.01f;
        if (at <= set + 0.002f) return;
        const auto c = fire.getBounds().toFloat().withHeight (100.0f).getCentre(); const float a = sk::rite::kPi * 0.75f;
        sk::rite::arc (g, c, 38.5f, -a + 2.0f * a * set, -a + 2.0f * a * at, juce::Colour (0xffff7a2e), 3.0f);
        sk::gm::diamond (g, sk::rite::onCircle (c, 38.5f, -a + 2.0f * a * at), 4.5f, sk::rite::pal().ink);
    }

    void mouseMove (const juce::MouseEvent& e) override { const int w = at (e.position); if (w != over) { over = w; setMouseCursor (w >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) return;
        const int w = at (e.position);
        if (w == kMatch) strike();
        else if (w >= kView) { if (showView) showView (w == kView ? 1 : viewNow && viewNow() == 2 ? 0 : 2); }
        else if (w >= kWay && w < kWay + kWays)
        {
            const int i = w - kWay;
            if (i < 2) set (cfl::pAtOnce, (float) i);
            else { const int p = i == 2 ? cfl::pHold : i == 3 ? cfl::pBack : i == 4 ? cfl::pRepeat : cfl::pTails; set (p, value (p) != 0 ? 0.0f : 1.0f); }
        }
        else if (w >= kEnd) set (cfl::pThen, (float) (w - kEnd));
        else if (w >= kLen) set (cfl::pLength, (float) (w - kLen));
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override { letGo(); }
    ~MatchStrip() override { if (pressed) set (cfl::pStrike, 0.0f); }

    // A click is a short press of the host's Strike switch (so a host that is recording writes it down); while the match is lit it puts it out.
    void strike()
    {
        const bool held = value (cfl::pHold) != 0;
        if (view.match != cfl::Match::cold && ! held) { proc.sendCommand (cfl::Dsp::cmdPutOut); return; }
        if (value (cfl::pStrike) != 0) { proc.sendCommand (cfl::Dsp::cmdStrike); return; }      // held on by the host already
        pressed = true; pressedAt = juce::Time::getMillisecondCounter(); set (cfl::pStrike, 1.0f);
    }

    juce::String getTooltip() override
    {
        const int w = at (getMouseXYRelative().toFloat());
        if (w == kMatch) return cfl::help (cfl::pStrike);
        if (w >= kView) return w == kView ? "When each card starts to burn and when it is fully hot." : "Rack view: the fire and the effects in a grid. Patch view: the same patch with its cables.";
        if (w >= kWay && w < kWay + kWays) { static const int p[kWays] = { cfl::pAtOnce, cfl::pAtOnce, cfl::pHold, cfl::pBack, cfl::pRepeat, cfl::pTails }; return cfl::help (p[w - kWay]); }
        if (w >= kEnd) return cfl::help (cfl::pThen);
        if (w >= kLen) return cfl::help (cfl::pLength);
        return road.contains (getMouseXYRelative().toFloat()) ? "The road of the fire: every card it reaches goes wild, from your track toward the Out. Right-click a card in the patch to keep the fire off it." : "";
    }

private:
    enum { kMatch = 0, kLen = 10, kEnd = 30, kWay = 40, kView = 50, kWays = 6 };
    struct Stop { float at; juce::String name; };

    static juce::String caption (const cfl::Dsp::View& v)
    {
        if (v.match == cfl::Match::waiting) return "Struck: it starts on the next bar line.";
        if (v.match == cfl::Match::burning)
        {
            if (v.seconds) return "Burning: it lands in " + juce::String (juce::jmax (0.0f, v.burnLeft), 1) + " seconds.";
            const int n = juce::jmax (1, (int) std::ceil (v.burnLeft - 0.001f));
            return n == 1 ? juce::String ("Burning: it lands on the next bar line.") : "Burning: it lands in " + juce::String (n) + " bars.";
        }
        if (v.match == cfl::Match::lit) return "Lit: it burns until you put it out.";
        return "Burnt out: silent until you put it out, strike again or stop the host.";
    }
    int at (juce::Point<float> p) const
    {
        if (matchR.contains (p)) return kMatch;
        for (int i = 0; i < cfl::Match::kLengths; ++i) if (lenR[i].contains (p)) return kLen + i;
        for (int i = 0; i < 3; ++i) if (endR[i].contains (p)) return kEnd + i;
        for (int i = 0; i < kWays; ++i) if (wayR[i].contains (p)) return kWay + i;
        for (int i = 0; i < 2; ++i) if (viewR[i].contains (p)) return kView + i;
        return -1;
    }
    bool wayOn (int i) const
    {
        if (i < 2) return value (cfl::pAtOnce) == i;
        return value (i == 2 ? cfl::pHold : i == 3 ? cfl::pBack : i == 4 ? cfl::pRepeat : cfl::pTails) != 0;
    }
    int value (int param) const { return juce::roundToInt (proc.state->getRawParameterValue (cfl::kParams[param].id)->load()); }
    void set (int param, float v)
    {
        auto* p = proc.state->getParameter (cfl::kParams[param].id);
        p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture();
    }
    void letGo() { if (pressed) { if (value (cfl::pHold) == 0 && juce::Time::getMillisecondCounter() - pressedAt < 200u && isTimerRunning()) { release = true; return; } pressed = release = false; set (cfl::pStrike, 0.0f); } }

    void timerCallback() override
    {
        if (release && juce::Time::getMillisecondCounter() - pressedAt >= 200u) { pressed = release = false; set (cfl::pStrike, 0.0f); }     // (long enough for any block to see it)
        const auto was = view; proc.copyView (view);
        if (graph.patchVersion() != version || ++slow >= 15) { slow = 0; version = graph.patchVersion(); readStops(); }
        const float now = graph.fire();
        const juce::String says = note ? note() : juce::String();
        if (view.match != was.match || view.match != cfl::Match::cold || now > 0.0f || now != shownFire || says != shownNote) { ++frame; repaint(); }
        shownFire = now; shownNote = says;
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
    static void label (juce::Graphics& g, juce::Rectangle<float> r, const char* t) { g.setColour (sk::rite::pal().dim); g.setFont (sk::gm::italic (15.5f)); g.drawText (t, r, juce::Justification::centredLeft, false); }
    static void key (juce::Graphics& g, juce::Rectangle<float> r, const char* t, bool on, bool hover)
    {
        sk::gm::key (g, r.withTrimmedBottom (1.5f), on, hover); g.setColour (sk::gm::keyInk (on)); g.setFont (sk::gm::book (15.0f));
        g.drawFittedText (t, r.toNearestInt().translated (0, -1), juce::Justification::centred, 1, 0.8f);
    }
    // the match's own flame, standing on `foot` and moving with the frame
    void drawFlame (juce::Graphics& g, juce::Point<float> foot, float w, float h) const
    {
        const float t = (float) frame * 0.31f, sway = std::sin (t) * w * 0.35f, tall = h * (0.86f + 0.14f * std::sin (t * 1.7f));
        for (int layer = 0; layer < 2; ++layer)
        {
            const float k = layer == 0 ? 1.0f : 0.52f, hw = w * 0.5f * k * 1.3f, hh = tall * k;
            juce::Path p; p.startNewSubPath (foot.x, foot.y);
            p.cubicTo (foot.x - hw * 1.5f, foot.y - hh * 0.10f, foot.x - hw * 0.7f, foot.y - hh * 0.55f, foot.x + sway * k, foot.y - hh);
            p.cubicTo (foot.x + hw * 0.5f, foot.y - hh * 0.6f, foot.x + hw * 1.6f, foot.y - hh * 0.2f, foot.x, foot.y); p.closeSubPath();
            g.setColour (layer == 0 ? juce::Colour (0xffff6a24).withAlpha (0.9f) : juce::Colour (0xffffdc98)); g.fillPath (p);
        }
    }

    ConflagrationProcessor& proc; cfl::Graph& graph; sk::rite::Node fire, mix; cfl::Dsp::View view;
    juce::Rectangle<float> matchR, lenLabel, barsLabel, secLabel, endLabel, road, lenR[cfl::Match::kLengths], endR[3], startLabel, wayR[kWays], viewR[2];
    std::vector<Stop> stops; int over = -1, version = -1, slow = 0, frame = 0; float shownFire = 0.0f; juce::String shownNote;
    bool pressed = false, release = false; juce::uint32 pressedAt = 0;
};
