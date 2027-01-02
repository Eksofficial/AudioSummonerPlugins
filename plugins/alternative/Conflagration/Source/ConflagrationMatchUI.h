#pragma once

// The strip under the patch: the match to strike, how long the fire takes, what comes after, and the road the flame runs, with the cards on it.

#include "ConflagrationProcessor.h"
#include "SkRite.h"
#include "ConflagrationFlame.h"
#include "ConflagrationSkin.h"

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
        { float wx = 262.0f; const float ww[kModes] = { 88.0f, 52.0f, 50.0f, 76.0f, 62.0f }; for (int i = 0; i < kModes; ++i) { modeR[i] = { wx, 121.0f, ww[i], 26.0f }; wx += ww[i] + 4.0f; } }
        viewR[0] = { 960.0f, 124.0f, 112.0f, 26.0f }; viewR[1] = { 1104.0f, 124.0f, 190.0f, 26.0f };
        { float wx = 626.0f; const float ww[kWays] = { 112.0f, 68.0f, 108.0f }; for (int i = 0; i < kWays; ++i) { wayR[i] = { wx, 121.0f, ww[i], 26.0f }; wx += ww[i] + 6.0f; } }
        for (int i = 0; i < cfl::Motion::kRates; ++i) rateR[i] = { 256.0f + (float) i * 49.0f, y, 46.0f, h };
        for (int i = 0; i < cfl::Motion::kShapes; ++i) shapeR[i] = { 676.0f + (float) i * 51.0f, y, 48.0f, h };
        for (int i = 0; i < 3; ++i) followR[i] = { 208.0f + (float) i * 243.0f, y, 232.0f, h };
        reachR = { 960.0f, 40.0f, 112.0f, 27.0f };
        for (int i = 0; i < 3; ++i) endR[i] = { 960.0f, 30.0f + (float) i * 28.5f, 112.0f, 26.0f };
        fire.setBounds (1100, 2, 100, 120); mix.setBounds (1212, 2, 92, 120);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& P = sk::rite::pal(); const auto& T = sk::gm::theme();
        const auto v = view; const bool hot = v.match != cfl::Match::cold;
        const float at = juce::jlimit (0.0f, 1.0f, graph.fire());
        const juce::Colour ember (0xffff6a24), hotInk = sk::gm::day() ? P.accent : juce::Colour (0xffffc27a);
        juce::ignoreUnused (T);
        cfl::skin::faceplate (g, getLocalBounds().toFloat().reduced (2.0f), 5);
        if (hot || at > 0.0f) { g.setColour (ember.withAlpha (0.6f)); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (3.5f), 3.0f, 1.2f); }
        for (float sx : { 12.0f, (float) getWidth() - 12.0f }) for (float sy : { 10.0f, (float) getHeight() - 10.0f }) { g.setColour (juce::Colour (0xff050404)); g.fillEllipse (sx - 3.5f, sy - 3.5f, 7.0f, 7.0f); g.setColour (cfl::skin::etch (0.7f)); g.drawEllipse (sx - 3.5f, sy - 3.5f, 7.0f, 7.0f, 0.8f); }
        // ---- the match: a paper key when there is something to put out
        sk::gm::key (g, matchR, hot, over == kMatch);
        const juce::Point<float> tail (matchR.getX() + 22.0f, matchR.getBottom() - 14.0f), head (matchR.getX() + 50.0f, matchR.getY() + 36.0f);
        g.setColour (juce::Colour (hot ? 0xff8a6a3c : 0xffb08a55)); g.drawLine (tail.x, tail.y, head.x, head.y, 4.0f);
        g.setColour (hot ? juce::Colour (0xff2a1712) : juce::Colour (0xffb0301c)); g.fillEllipse (head.x - 5.2f, head.y - 6.2f, 10.4f, 12.4f);
        if (hot && v.match != cfl::Match::burnt) { sk::rite::glow (g, head.translated (0.0f, -8.0f), 26.0f, ember, 0.55f); drawFlame (g, { head.x, head.y + 6.0f }, 11.0f, 34.0f); }
        const auto keyInk = sk::gm::keyInk (hot);
        g.setColour (keyInk); g.setFont (sk::gm::book (24.0f));
        const int m = value (cfl::pMode); const bool trig = cfl::Motion::triggered (m);
        const juce::String big = ! trig ? juce::String (juce::roundToInt (at * 100.0f)) + " %" : juce::String (m == cfl::Motion::gate ? "Hold" : hot ? "Put out" : "Strike");
        g.drawText (big, juce::Rectangle<float> (matchR.getX() + 72.0f, matchR.getY() + 22.0f, matchR.getWidth() - 78.0f, 28.0f), juce::Justification::centredLeft, false);
        g.setColour (keyInk.withAlpha (0.8f)); g.setFont (sk::gm::italic (15.0f));
        g.drawText (m == cfl::Motion::lfo ? "the swing" : m == cfl::Motion::follower ? "follows" : m == cfl::Motion::macro ? "by hand" : m == cfl::Motion::gate ? "the gate" : hot ? "the fire" : "the match", juce::Rectangle<float> (matchR.getX() + 73.0f, matchR.getY() + 48.0f, matchR.getWidth() - 78.0f, 20.0f), juce::Justification::centredLeft, false);
        // ---- the controls of the way it moves
        const int len = value (cfl::pLength), end = value (cfl::pThen);
        if (trig)
        {
            label (g, lenLabel, m == cfl::Motion::gate ? "Hold a length to burn" : "The fire reaches the Out in"); label (g, barsLabel, "bars"); label (g, secLabel, "seconds");
            static const char* const ln[] = { "1", "2", "4", "8", "16", "2", "5", "10" };
            for (int i = 0; i < cfl::Match::kLengths; ++i) key (g, lenR[i], ln[i], i == len, over == kLen + i);
        }
        else if (m == cfl::Motion::lfo)
        {
            label (g, lenLabel.withWidth (48.0f), "Cycle"); static const char* const rn[] = { "8 bar", "4 bar", "2 bar", "1 bar", "1/2", "1/4", "1/8", "1/16" };
            for (int i = 0; i < cfl::Motion::kRates; ++i) key (g, rateR[i], rn[i], i == value (cfl::pRate), over == kRate + i);
            for (int i = 0; i < cfl::Motion::kShapes; ++i)
            {
                const bool on = i == value (cfl::pShape); key (g, shapeR[i], "", on, over == kShape + i);
                juce::Path p; const auto r = shapeR[i].reduced (10.0f, 7.0f);
                for (int k = 0; k <= 40; ++k) { const double ph = juce::jmin (0.999, k / 40.0); const juce::Point<float> pt (r.getX() + r.getWidth() * (float) k / 40.0f, r.getBottom() - r.getHeight() * (float) cfl::Motion::shape (i, ph)); if (k == 0) p.startNewSubPath (pt); else p.lineTo (pt); }
                g.setColour (sk::gm::keyInk (on)); g.strokePath (p, juce::PathStrokeType (1.6f));
            }
        }
        else if (m == cfl::Motion::follower) { bar (g, followR[0], "Sensitivity", cfl::pSens); bar (g, followR[1], "Attack", cfl::pAttack); bar (g, followR[2], "Release", cfl::pRelease); }
        else { g.setColour (P.dim); g.setFont (sk::gm::italic (15.5f)); g.drawText ("The Fire dial alone drives it: turn it, or automate it in your host.", juce::Rectangle<float> (208.0f, 13.0f, 700.0f, 27.0f), juce::Justification::centredLeft, false); }
        if (m == cfl::Motion::sequencer) { label (g, endLabel, "Then"); for (int i = 0; i < 3; ++i) key (g, endR[i], cfl::kThenNames[i], i == end, over == kEnd + i); }
        if (m == cfl::Motion::lfo || m == cfl::Motion::follower) { label (g, endLabel.translated (0.0f, 8.0f), "Reaches"); bar (g, reachR, "", cfl::pReach); }
        for (float x : { 943.0f, 1088.0f }) { g.setColour (sk::gm::gold (0.3f)); g.fillRect (x, 14.0f, 1.0f, (float) getHeight() - 28.0f); }
        label (g, startLabel, "Drive");
        for (int i = 0; i < kModes; ++i) key (g, modeR[i], cfl::kDriveNames[i], i == m, over == kMode + i);
        static const char* const wn[kWays] = { "There and back", "Repeat", "Tails ring out" };
        for (int i = 0; i < kWays; ++i) if (wayShown (i)) key (g, wayR[i], wn[i], value (kWayParam[i]) != 0, over == kWay + i);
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
            cfl::skin::jack (g, { x, y }, 9.0f, lit);
            const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), s.name) + 8.0f, tx = juce::jlimit (x0 - 5.0f, x1 + 5.0f - w, x - w * 0.5f);
            if (tx < free) continue;
            g.setColour (lit ? hotInk : P.ink); g.drawText (s.name, juce::Rectangle<float> (tx, y + 9.0f, w, 18.0f), juce::Justification::centred, false); free = tx + w;
        }
        g.setColour (P.dim); g.setFont (sk::gm::italic (14.0f));
        const juce::String line = hot ? (value (cfl::pMode) == cfl::Motion::gate ? juce::String ("Held: let go and it drops.") : caption (v)) : note ? sk::gm::tidy (note()) : juce::String();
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
        const int w = at (e.position), m = value (cfl::pMode);
        if (w == kMatch) { if (cfl::Motion::triggered (m)) strike(); }
        else if (w >= kBar) { dragBar = w - kBar; proc.state->getParameter (cfl::kParams[dragBar].id)->beginChangeGesture(); slide (e.position.x); }
        else if (w >= kShape) set (cfl::pShape, (float) (w - kShape));
        else if (w >= kRate) set (cfl::pRate, (float) (w - kRate));
        else if (w >= kMode) { letGoNow(); set (cfl::pMode, (float) (w - kMode)); }
        else if (w >= kView) { if (showView) showView (w == kView ? 1 : viewNow && viewNow() == 2 ? 0 : 2); }
        else if (w >= kWay) set (kWayParam[w - kWay], value (kWayParam[w - kWay]) != 0 ? 0.0f : 1.0f);
        else if (w >= kEnd) set (cfl::pThen, (float) (w - kEnd));
        else if (w >= kLen) { set (cfl::pLength, (float) (w - kLen)); if (m == cfl::Motion::gate) strike(); }
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (dragBar >= 0) slide (e.position.x); }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragBar >= 0) { proc.state->getParameter (cfl::kParams[dragBar].id)->endChangeGesture(); dragBar = -1; }
        letGo();
    }
    ~MatchStrip() override { letGoNow(); }

    // A press of the host's Strike switch (so a host that is recording writes it down). Sequencer: a click strikes, or puts a lit match out.
    // Gate: it burns for as long as the press is held.
    void strike()
    {
        const bool gate = value (cfl::pMode) == cfl::Motion::gate;
        if (! gate && view.match != cfl::Match::cold) { proc.sendCommand (cfl::Dsp::cmdPutOut); return; }
        if (! gate && value (cfl::pStrike) != 0) { proc.sendCommand (cfl::Dsp::cmdStrike); return; }      // held on by the host already
        pressed = true; release = false; pressedAt = juce::Time::getMillisecondCounter(); set (cfl::pStrike, 1.0f);
    }

    juce::String getTooltip() override
    {
        const int w = at (getMouseXYRelative().toFloat());
        if (w == kMatch) return cfl::help (cfl::pStrike);
        if (w >= kBar) return cfl::help (w - kBar);
        if (w >= kShape) return cfl::help (cfl::pShape);
        if (w >= kRate) return cfl::help (cfl::pRate);
        if (w >= kMode) return cfl::help (cfl::pMode);
        if (w >= kView) return w == kView ? "When each card starts to burn and when it is fully hot." : "Rack view: the fire and the effects in a grid. Patch view: the same patch with its cables.";
        if (w >= kWay && w < kWay + kWays) return cfl::help (kWayParam[w - kWay]);
        if (w >= kEnd) return cfl::help (cfl::pThen);
        if (w >= kLen) return cfl::help (cfl::pLength);
        return road.contains (getMouseXYRelative().toFloat()) ? "The road of the fire: every card it reaches goes wild, from your track toward the Out. Right-click a card in the patch to keep the fire off it." : "";
    }

private:
    enum { kMatch = 0, kLen = 10, kEnd = 30, kWay = 40, kView = 50, kMode = 60, kRate = 70, kShape = 80, kBar = 100, kWays = 3, kModes = 5 };
    static inline const int kWayParam[kWays] = { cfl::pBack, cfl::pRepeat, cfl::pTails };
    bool wayShown (int i) const { const int m = value (cfl::pMode); return cfl::Motion::triggered (m) || (i == 2 && m == cfl::Motion::macro); }
    // a bar that is dragged: its label inside, filled as far as the setting stands
    void bar (juce::Graphics& g, juce::Rectangle<float> r, const char* name, int param) const
    {
        auto* p = proc.state->getParameter (cfl::kParams[param].id); const float v = p->getValue();
        g.setColour (juce::Colour (sk::gm::screenTheme().well)); g.fillPath (sk::gm::cut (r, 4.0f));
        g.setColour (juce::Colour (0xff8a3418)); g.fillRect (r.getX() + 2.0f, r.getY() + 2.0f, (r.getWidth() - 4.0f) * v, r.getHeight() - 4.0f);
        g.setColour (sk::gm::gold (0.5f)); g.strokePath (sk::gm::cut (r, 4.0f), juce::PathStrokeType (1.0f));
        const float raw = proc.state->getRawParameterValue (cfl::kParams[param].id)->load();
        const juce::String val = juce::String (juce::roundToInt (raw)) + (param == cfl::pAttack || param == cfl::pRelease ? " ms" : " %");
        g.setColour (juce::Colour (0xfff2e6c8)); g.setFont (sk::gm::book (15.0f));
        g.drawText (name, r.reduced (9.0f, 0.0f), juce::Justification::centredLeft, false); g.drawText (val, r.reduced (9.0f, 0.0f), juce::Justification::centredRight, false);
    }
    juce::Rectangle<float> barRect (int param) const { return param == cfl::pReach ? reachR : followR[param == cfl::pSens ? 0 : param == cfl::pAttack ? 1 : 2]; }
    void slide (float x)
    {
        const auto r = barRect (dragBar); proc.state->getParameter (cfl::kParams[dragBar].id)->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (x - r.getX() - 2.0f) / (r.getWidth() - 4.0f))); repaint();
    }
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
        const int m = value (cfl::pMode);
        if (matchR.contains (p)) return kMatch;
        for (int i = 0; i < kModes; ++i) if (modeR[i].contains (p)) return kMode + i;
        for (int i = 0; i < 2; ++i) if (viewR[i].contains (p)) return kView + i;
        for (int i = 0; i < kWays; ++i) if (wayShown (i) && wayR[i].contains (p)) return kWay + i;
        if (cfl::Motion::triggered (m)) for (int i = 0; i < cfl::Match::kLengths; ++i) if (lenR[i].contains (p)) return kLen + i;
        if (m == cfl::Motion::sequencer) for (int i = 0; i < 3; ++i) if (endR[i].contains (p)) return kEnd + i;
        if (m == cfl::Motion::lfo) { for (int i = 0; i < cfl::Motion::kRates; ++i) if (rateR[i].contains (p)) return kRate + i; for (int i = 0; i < cfl::Motion::kShapes; ++i) if (shapeR[i].contains (p)) return kShape + i; }
        if (m == cfl::Motion::follower) for (int q : { cfl::pSens, cfl::pAttack, cfl::pRelease }) if (barRect (q).contains (p)) return kBar + q;
        if ((m == cfl::Motion::lfo || m == cfl::Motion::follower) && reachR.contains (p)) return kBar + cfl::pReach;
        return -1;
    }
    int value (int param) const { return juce::roundToInt (proc.state->getRawParameterValue (cfl::kParams[param].id)->load()); }
    void set (int param, float v)
    {
        auto* p = proc.state->getParameter (cfl::kParams[param].id);
        p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture();
    }
    void letGoNow() { if (pressed) { pressed = release = false; set (cfl::pStrike, 0.0f); } }
    void letGo()
    {
        if (! pressed) return;
        const juce::uint32 least = value (cfl::pMode) == cfl::Motion::gate ? 60u : 200u;      // long enough for any block to see it
        if (juce::Time::getMillisecondCounter() - pressedAt < least && isTimerRunning()) { release = true; return; }
        letGoNow();
    }

    void timerCallback() override
    {
        if (release && juce::Time::getMillisecondCounter() - pressedAt >= 60u && (value (cfl::pMode) == cfl::Motion::gate || juce::Time::getMillisecondCounter() - pressedAt >= 200u)) letGoNow();
        const auto was = view; proc.copyView (view);
        if (graph.patchVersion() != version || ++slow >= 15) { slow = 0; version = graph.patchVersion(); readStops(); }
        const float now = graph.fire();
        const juce::String says = note ? note() : juce::String();
        int now_ = 0; for (int q : { cfl::pMode, cfl::pBack, cfl::pRepeat, cfl::pTails, cfl::pRate, cfl::pShape, cfl::pReach, cfl::pSens, cfl::pAttack, cfl::pRelease, cfl::pLength, cfl::pThen }) now_ = now_ * 31 + value (q);
        if (now_ != shownSettings) { shownSettings = now_; repaint(); }      // (set by the host, or a session)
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
    juce::Rectangle<float> matchR, lenLabel, barsLabel, secLabel, endLabel, road, lenR[cfl::Match::kLengths], endR[3], startLabel, wayR[kWays], viewR[2], modeR[kModes], rateR[cfl::Motion::kRates], shapeR[cfl::Motion::kShapes], followR[3], reachR;
    int dragBar = -1, shownSettings = 0;
    std::vector<Stop> stops; int over = -1, version = -1, slow = 0, frame = 0; float shownFire = 0.0f; juce::String shownNote;
    bool pressed = false, release = false; juce::uint32 pressedAt = 0;
};
