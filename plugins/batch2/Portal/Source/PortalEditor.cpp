#include "PortalEditor.h"

using namespace prt;

namespace
{
    void portalPalette()
    {
        // Classic: night stone, gate violet, old silver
        skc::classic() = { juce::Colour (0xff0d0c12), juce::Colour (0xff16141e), juce::Colour (0xff121019), juce::Colour (0xff2e2a3d),
                           juce::Colour (0xff403a55), juce::Colour (0xffe8e4f2), juce::Colour (0xff958fa8), juce::Colour (0xffa47cff),
                           juce::Colour (0xffd8c69a), juce::Colour (0xffe06a5a), juce::Colour (0xff221d33), juce::Colour (0xfff8f4ff),
                           juce::Colour (0xffc9b0ff), juce::Colour (0xff16141e), juce::Colour (0xff3a2a66) };
        // Grimoire: this plugin's own colour
        skc::grimoireAccent() = { juce::Colour (0xff9a6cf0), juce::Colour (0xffc3a6ff), juce::Colour (0xffd8c69a), juce::Colour (0xff1c1230) };
    }

    juce::Colour realmColour (int r)
    {
        const juce::Colour c[5] = { juce::Colour (0xff8a5cff), juce::Colour (0xff3fc8c0), juce::Colour (0xfff0e6b0),
                                    juce::Colour (0xffff6a2a), juce::Colour (0xffc8d2e0) };
        return c[juce::jlimit (0, 4, r)];
    }

    constexpr double kMaxM = 28.0;

    // ---- the small pictures of the cards (150 x 46 drawings, scaled into the card's picture box)
    struct Art
    {
        juce::Rectangle<float> r; float sx, sy;
        Art (juce::Rectangle<float> box) : r (box), sx (box.getWidth() / 150.0f), sy (box.getHeight() / 46.0f) {}
        juce::Point<float> at (float x, float y) const { return { r.getX() + x * sx, r.getY() + y * sy }; }
        void dot (juce::Graphics& g, float x, float y, float rad) const { const auto p = at (x, y); g.fillEllipse (p.x - rad * sx, p.y - rad * sy, rad * 2.0f * sx, rad * 2.0f * sy); }
        void ring (juce::Graphics& g, float x, float y, float rx, float ry, float w = 1.0f) const
        { const auto p = at (x, y); g.drawEllipse (p.x - rx * sx, p.y - ry * sy, rx * 2.0f * sx, ry * 2.0f * sy, w); }
        void line (juce::Graphics& g, float x0, float y0, float x1, float y1, float w = 1.0f) const { g.drawLine (juce::Line<float> (at (x0, y0), at (x1, y1)), w); }
    };

    // Every picture reads the card's parameters live (pv (index) = the current value) and is deterministic.
    using PV = std::function<float (int)>;
    constexpr float kPi = juce::MathConstants<float>::pi;

    float norm (float v, float lo, float hi) { return juce::jlimit (0.0f, 1.0f, (v - lo) / (hi - lo)); }

    // a spot on the little top view (you at 75,23): direction (0 ahead, + right) and distance
    juce::Point<float> spot (float dirDeg, float dist)
    {
        const float f = std::sqrt (norm (dist, 0.4f, 28.0f)), an = dirDeg * kPi / 180.0f;
        return { 75.0f + 62.0f * f * std::sin (an), 23.0f - 19.0f * f * std::cos (an) };
    }

    // Distance, Direction, Height, Our World: the sound on a top view; its distance and direction place it, the Height
    // is a stem up or down, Our World widens the rings of room round it
    void artSound (juce::Graphics& g, juce::Rectangle<float> box, const PV& pv)
    {
        const Art a (box);
        const float h = pv (pHeight), rm = pv (pRoom) / 100.0f;
        const auto p = spot (pv (pDir), pv (pDist));
        g.saveState();
        g.reduceClipRegion (box.toNearestInt());
        g.setColour (skc::border);
        a.ring (g, 75, 23, 62, 19, 0.8f);
        a.ring (g, 75, 23, 31, 9.5f, 0.8f);
        g.setColour (skc::dim.withAlpha (0.5f));
        a.line (g, 75, 23, p.x, p.y, 0.8f);
        for (int k = 0; k < 2; ++k)
        {
            g.setColour (skc::steel.withAlpha ((0.15f + 0.65f * rm) * (k == 0 ? 1.0f : 0.55f)));
            const float rr = (3.5f + (float) k * 3.5f) * (0.5f + 1.7f * rm);
            a.ring (g, p.x, p.y, rr, rr * 0.7f, 0.9f);
        }
        const float stem = h / 60.0f * 13.0f;
        g.setColour (skc::dim);
        a.line (g, p.x, p.y, p.x, p.y - stem, 1.0f);
        g.setColour (skc::brass);
        a.dot (g, p.x, p.y - stem, 1.3f);
        a.dot (g, p.x, p.y, 3.0f);
        g.setColour (skc::text);
        a.dot (g, 75, 23, 2.2f);
        g.restoreState();
    }

    // Crossing, Gate Direction, Gate Distance, Warp: the gate stands where the two say; Warp makes its swirl and glow
    // stronger; a spark rides the way from you to the gate as far as Crossing says
    void artGate (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour c, const PV& pv)
    {
        const Art a (box);
        const float cr = pv (pCrossing) / 100.0f, wp = pv (pWarp) / 100.0f;
        const auto p = spot (pv (pGateDir), pv (pGateDist));
        g.saveState();
        g.reduceClipRegion (box.toNearestInt());
        g.setColour (skc::border);
        a.ring (g, 75, 23, 62, 19, 0.8f);
        g.setColour (skc::dim.withAlpha (0.35f));
        a.line (g, 75, 23, p.x, p.y, 0.8f);
        g.setColour (c.withAlpha (0.8f));
        a.line (g, 75, 23, 75.0f + (p.x - 75.0f) * cr, 23.0f + (p.y - 23.0f) * cr, 1.4f);
        g.setColour (c.withAlpha (0.08f + 0.3f * wp));
        a.dot (g, p.x, p.y, 7.0f + 8.0f * wp);
        g.setColour (skc::text.withAlpha (0.8f));
        for (int i = 0; i < 10; ++i)
        {
            const float t = (float) i / 10.0f * 2.0f * kPi;
            a.dot (g, p.x + 8.5f * std::cos (t), p.y + 7.5f * std::sin (t), 0.9f);
        }
        g.setColour (c.withAlpha (0.3f + 0.7f * wp));
        for (int arm = 0; arm < 3; ++arm)
        {
            juce::Path s;
            for (int i = 0; i <= 12; ++i)
            {
                const float t = (float) i / 12.0f, an = (float) arm * 2.094f + t * (2.5f + 3.0f * wp), rr = 7.0f * (1.0f - t);
                const auto q = a.at (p.x + rr * std::cos (an), p.y + rr * 0.9f * std::sin (an));
                if (i == 0) s.startNewSubPath (q); else s.lineTo (q);
            }
            g.strokePath (s, juce::PathStrokeType (0.8f + 0.6f * wp));
        }
        g.setColour (skc::spark);
        a.dot (g, 75.0f + (p.x - 75.0f) * cr, 23.0f + (p.y - 23.0f) * cr, 2.4f);
        g.setColour (skc::text);
        a.dot (g, 75, 23, 2.0f);
        g.restoreState();
    }

    // Orbit, Loop Time, Tempo Sync, Doppler: one ring for each turn (none at 0), the trail behind the sound is longer the
    // faster the loop, on the side it travels (the other way when negative); Sync lays bar ticks under it; Doppler puts
    // pressure waves in front of the sound
    void artOrbit (juce::Graphics& g, juce::Rectangle<float> box, const PV& pv)
    {
        const Art a (box);
        const float turns = pv (pOrbit), speed = 1.0f - norm (pv (pRate), 0.5f, 60.0f);
        const int nt = (int) std::lround (std::abs (turns)), sync = juce::jlimit (0, 5, (int) std::lround (pv (pSync)));
        const bool dop = pv (pDoppler) > 0.5f;
        const float sg = turns < 0.0f ? -1.0f : 1.0f;
        g.saveState();
        g.reduceClipRegion (box.toNearestInt());
        const float cx = 75.0f, cy = 21.0f;
        auto pos = [&] (float ang, float k) { return juce::Point<float> (cx + 52.0f * k * std::cos (ang), cy + 15.0f * k * std::sin (ang)); };
        for (int i = 0; i < juce::jmax (1, nt); ++i)
        {
            const float k = nt <= 1 ? 1.0f : 0.45f + 0.55f * (float) (i + 1) / (float) nt;
            g.setColour (nt == 0 ? skc::border : skc::brass.withAlpha (0.35f + 0.5f * (float) (i + 1) / (float) juce::jmax (1, nt)));
            a.ring (g, cx, cy, 52.0f * k, 15.0f * k, 0.9f);
        }
        const float lead = -0.7f;
        const int trailN = nt == 0 ? 0 : 3 + (int) std::lround (speed * 8.0f);
        for (int k = trailN; k >= 1; --k)
        {
            const auto q = pos (lead - sg * (float) k * 0.16f, 1.0f);
            g.setColour (skc::brass.withAlpha (0.55f * (1.0f - (float) k / (float) (trailN + 1))));
            a.dot (g, q.x, q.y, 2.4f - 1.4f * (float) k / (float) trailN);
        }
        const auto L = pos (lead, 1.0f), L2 = pos (lead + sg * 0.05f, 1.0f);
        g.setColour (nt == 0 ? skc::dim : skc::brass);
        a.dot (g, L.x, L.y, 3.0f);
        if (dop && nt > 0)
        {
            const float dx = L2.x - L.x, dy = L2.y - L.y, m = std::max (0.001f, std::hypot (dx, dy)), ux = dx / m, uy = dy / m;
            for (int k = 0; k < 3; ++k)
            {
                g.setColour (skc::steel.withAlpha (0.85f - 0.25f * (float) k));
                const float d = 6.0f + 4.0f * (float) k;
                a.line (g, L.x + ux * d - uy * 4.0f, L.y + uy * d + ux * 4.0f, L.x + ux * d + uy * 4.0f, L.y + uy * d - ux * 4.0f, 1.0f);
            }
        }
        g.setColour (skc::text);
        a.dot (g, cx, cy, 1.8f);
        if (sync > 0)
        {
            static const int nb[6] = { 0, 1, 2, 4, 8, 16 };
            const int n = nb[sync];
            g.setColour (skc::dim);
            for (int i = 0; i <= n; ++i)
                a.line (g, 20.0f + 110.0f * (float) i / (float) n, 40.0f, 20.0f + 110.0f * (float) i / (float) n, (i % 4 == 0 ? 36.0f : 38.0f), 1.0f);
            a.line (g, 20, 40, 130, 40, 0.8f);
        }
        g.restoreState();
    }

    // Wormhole, Crossing Sound, Pull Time, Time Inside: the crossing's sound as a shape in time: it rises over the Pull,
    // rests for the Time Inside, then falls (half the Pull); the height is the Crossing Sound; the Wormhole is rings of
    // tunnel round the rest
    void artPassage (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour c, const PV& pv)
    {
        const Art a (box);
        const float rise = pv (pRise) / 100.0f, pull = pv (pPull), hold = pv (pHold), worm = pv (pWorm) / 100.0f;
        const float tBack = pull * 0.5f, total = pull + hold + tBack;
        const float x0 = 14.0f, W = 122.0f, xa = x0 + W * pull / total, xb = xa + W * hold / total, xc = x0 + W;
        const float base = 40.0f, top = base - (5.0f + 30.0f * rise), mid = base - (5.0f + 30.0f * rise) * 0.35f;
        g.saveState();
        g.reduceClipRegion (box.toNearestInt());
        juce::Path env;
        env.startNewSubPath (a.at (x0, base));
        env.quadraticTo (a.at (x0 + (xa - x0) * 0.75f, base), a.at (xa, top));
        env.lineTo (a.at (xa + 2.0f, mid));
        env.lineTo (a.at (xb, mid));
        env.quadraticTo (a.at (xb + (xc - xb) * 0.3f, mid), a.at (xc, base));
        auto fill = env;
        fill.closeSubPath();
        g.setColour (c.withAlpha (0.1f + 0.22f * rise));
        g.fillPath (fill);
        g.setColour (c.withAlpha (0.5f + 0.5f * rise));
        g.strokePath (env, juce::PathStrokeType (1.4f));
        g.setColour (skc::border);
        a.line (g, x0, base, xc, base, 0.8f);
        g.setColour (skc::dim);
        a.line (g, xa, base, xa, base + 3.0f, 1.0f);
        a.line (g, xb, base, xb, base + 3.0f, 1.0f);
        const int rings = (int) std::lround (worm * 4.0f);
        const float mx = (xa + xb) * 0.5f, my = (top + mid) * 0.5f - 2.0f;
        for (int k = 0; k < rings; ++k)
        {
            g.setColour (skc::brass.withAlpha (0.25f + 0.6f * worm));
            const float rr = 3.0f + 3.2f * (float) k;
            a.ring (g, mx, my, rr * 1.4f, rr, 0.9f);
        }
        g.restoreState();
    }

    // Length, Curve, Direction, Bars: the transition drawn small: its length is how wide it is, its curve and direction
    // are its shape, and Bars (when the unit is Bars) is the ticks under it
    void artCrossing (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour c, const PV& pv)
    {
        const Art a (box);
        const int unit = pv (pTUnit) > 0.5f ? 1 : 0, bars = (int) std::lround (pv (pTBars));
        const int curve = juce::jlimit (0, 4, (int) std::lround (pv (pTCurve))), dir = juce::jlimit (0, 2, (int) std::lround (pv (pTDir)));
        const double lenS = transitionSeconds (pv (pTLen), unit, bars, 120.0), holdF = transitionHoldFrac (pv (pHold), lenS);
        const float w = 118.0f * (0.3f + 0.7f * std::sqrt (norm ((float) lenS, 0.5f, 30.0f))), x0 = 75.0f - w * 0.5f;
        const float top = 7.0f, base = 37.0f;
        g.saveState();
        g.reduceClipRegion (box.toNearestInt());
        g.setColour (skc::border);
        a.line (g, x0 - 4.0f, base, x0 + w + 4.0f, base, 0.8f);
        a.line (g, x0 - 4.0f, top, x0 + w + 4.0f, top, 0.8f);
        juce::Path ln, fl;
        for (int i = 0; i <= 40; ++i)
        {
            const double u = (double) i / 40.0, s = transitionShape (dir, curve, u, holdF).s;
            const auto q = a.at (x0 + w * (float) u, base - (base - top) * (float) s);
            if (i == 0) { ln.startNewSubPath (q); fl.startNewSubPath (a.at (x0, base)); fl.lineTo (q); }
            else { ln.lineTo (q); fl.lineTo (q); }
        }
        fl.lineTo (a.at (x0 + w, base));
        fl.closeSubPath();
        g.setColour (c.withAlpha (0.14f));
        g.fillPath (fl);
        g.setColour (c.withAlpha (0.95f));
        g.strokePath (ln, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));
        g.setColour (unit == 1 ? skc::brass : skc::dim);
        const int nt = unit == 1 ? juce::jlimit (1, 16, bars) : 1;
        for (int i = 0; i <= nt; ++i)
            a.line (g, x0 + w * (float) i / (float) nt, base + 1.0f, x0 + w * (float) i / (float) nt, base + (unit == 1 ? 5.0f : 3.0f), 1.0f);
        g.restoreState();
    }

    // Output, Ceiling, Width: the seal swells with the level; the two dots on its left spread with the Width; on its right
    // three bars rise with the level and are cut flat at the Ceiling line
    void artSeal (juce::Graphics& g, juce::Rectangle<float> box, const PV& pv)
    {
        const Art a (box);
        const float lv = norm (pv (pOutput), -24.0f, 12.0f), wd = pv (pWidth) / 100.0f, ce = norm (pv (pCeiling), -12.0f, 0.0f);
        g.setColour (skc::brass);
        a.ring (g, 75, 23, 8.0f + 12.0f * lv, 8.0f + 12.0f * lv, 1.0f + 0.8f * lv);
        g.setColour (skc::border);
        a.line (g, 63, 23, 87, 23);
        a.line (g, 75, 11, 75, 35);
        g.setColour (skc::dim.withAlpha (0.4f + 0.6f * wd));
        a.line (g, 37.0f - 4.0f - 16.0f * wd, 23, 37.0f + 4.0f + 16.0f * wd, 23, 0.8f);
        a.dot (g, 37.0f - 4.0f - 16.0f * wd, 23, 2.4f);
        a.dot (g, 37.0f + 4.0f + 16.0f * wd, 23, 2.4f);
        const float base = 40.0f, cy = 40.0f - (8.0f + 28.0f * ce);
        for (int i = 0; i < 3; ++i)
        {
            const float h = (6.0f + 28.0f * lv) * (i == 1 ? 1.0f : (i == 0 ? 0.7f : 0.85f));
            const float top = juce::jmax (cy, base - h), x = 104.0f + (float) i * 9.0f;
            g.setColour (skc::brass.withAlpha (base - h < cy ? 1.0f : 0.7f));
            g.fillRect (juce::Rectangle<float> (a.at (x, top), a.at (x + 6.0f, base)));
        }
        g.setColour (skc::alert.withAlpha (0.8f));
        a.line (g, 100, cy, 134, cy);
    }

    // a small gold caption on the plate: paints text, takes no clicks
    class Caption : public juce::Component
    {
    public:
        explicit Caption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (skc::brass);
            g.setFont (grimoire::on() ? grimoire::display (13.0f).withExtraKerningFactor (0.1f) : skc::title (10.5f));
            g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
        }
    private:
        juce::String text;
    };

    // the small gear on the plate: opens a call-out
    class GearButton : public juce::Button
    {
    public:
        GearButton() : juce::Button ("extras") {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto b = getLocalBounds().toFloat().reduced (3.0f);
            const auto c = b.getCentre();
            const float r = b.getWidth() * 0.5f;
            g.setColour (down || over ? skc::text : skc::brass);
            for (int i = 0; i < 8; ++i)
            {
                const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi;
                g.drawLine (c.x + std::cos (a) * r * 0.7f, c.y + std::sin (a) * r * 0.7f, c.x + std::cos (a) * r, c.y + std::sin (a) * r, 2.2f);
            }
            g.drawEllipse (c.x - r * 0.68f, c.y - r * 0.68f, r * 1.36f, r * 1.36f, 1.4f);
            g.drawEllipse (c.x - r * 0.26f, c.y - r * 0.26f, r * 0.52f, r * 0.52f, 1.2f);
        }
    };

    // A choice parameter as a stepper: the label, and under it a box with the current choice between two arrows
    // (click the left third for the previous, anywhere else for the next). Short names fit the narrow cards.
    class ChoiceStep : public juce::Component, public juce::SettableTooltipClient,
                       private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
    {
    public:
        ChoiceStep (sk::SkProcessorBase& p, int paramIndex, const juce::String& labelText, juce::StringArray shortNames = {})
            : proc (p), idx (paramIndex), label (labelText), names (std::move (shortNames))
        {
            setTooltip (p.paramHelp (paramIndex));
            proc.state->addParameterListener (proc.info (idx).id, this);
        }
        ~ChoiceStep() override { proc.state->removeParameterListener (proc.info (idx).id, this); }

        void paint (juce::Graphics& g) override
        {
            const int n = proc.info (idx).numChoices, cur = juce::jlimit (0, n - 1, (int) std::lround (proc.getParam (idx)));
            g.setFont (skc::sans (11.5f));
            g.setColour (skc::dim);
            g.drawText (skc::tr (label), 0, 0, getWidth(), 15, juce::Justification::centredLeft, true);
            const auto box = juce::Rectangle<float> (0.0f, 16.0f, (float) getWidth(), (float) getHeight() - 16.0f).reduced (0.5f);
            g.setColour (skc::bg.withAlpha (0.6f));
            g.fillRoundedRectangle (box, 3.0f);
            g.setColour (hover ? skc::brass : skc::border);
            g.drawRoundedRectangle (box, 3.0f, 1.0f);
            for (int side = 0; side < 2; ++side)
            {
                const float x = side == 0 ? box.getX() + 8.0f : box.getRight() - 8.0f, d = side == 0 ? 1.0f : -1.0f, cy = box.getCentreY();
                juce::Path ch;
                ch.startNewSubPath (x + d * 2.5f, cy - 3.5f);
                ch.lineTo (x - d * 1.5f, cy);
                ch.lineTo (x + d * 2.5f, cy + 3.5f);
                g.setColour (hover && ((side == 0) == (hoverX < getWidth() / 3)) ? skc::brass : skc::dim);
                g.strokePath (ch, juce::PathStrokeType (1.2f));
            }
            g.setColour (skc::text);
            g.setFont (skc::sans (11.0f, true));
            const juce::String t = cur < names.size() ? names[cur] : juce::String (proc.info (idx).choices[cur]);
            g.drawFittedText (skc::tr (t), box.toNearestInt().reduced (15, 0), juce::Justification::centred, 1, 0.7f);
        }
        void mouseMove (const juce::MouseEvent& e) override { hover = true; hoverX = e.x; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const int n = proc.info (idx).numChoices, cur = (int) std::lround (proc.getParam (idx));
            const int next = e.x < getWidth() / 3 ? (cur + n - 1) % n : (cur + 1) % n;
            proc.setParamFromUi (idx, (float) next);
            repaint();
        }
    private:
        void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
        void handleAsyncUpdate() override { repaint(); }
        sk::SkProcessorBase& proc;
        int idx;
        juce::String label;
        juce::StringArray names;
        bool hover = false;
        int hoverX = 0;
    };

    // The body of a card: the dial, then its rows (sliders, steppers or switches), 181 high (as Beastiary's cards)
    class CardBody : public juce::Component
    {
    public:
        enum Kind { slider, stepper, toggle };
        struct Item { int param; juce::String label; Kind kind; juce::StringArray names; };

        CardBody (sk::SkProcessorBase& p, int dialParam, const juce::String& dialLabel, std::vector<Item> items)
        {
            knob = std::make_unique<sk::ui::Knob> (p, dialParam, dialLabel);
            addAndMakeVisible (*knob);
            for (auto& it : items)
            {
                Entry e;
                e.param = it.param;
                if (it.kind == slider)
                {
                    auto r = std::make_unique<sk::ui::Row> (p, it.param, it.label);
                    r->setStacked (true);
                    e.row = r.get(); e.c = std::move (r); e.h = 30; e.adv = 33;
                }
                else if (it.kind == stepper)
                {
                    e.c = std::make_unique<ChoiceStep> (p, it.param, it.label.isEmpty() ? juce::String (p.info (it.param).name) : it.label, it.names);
                    e.h = 30; e.adv = 33;
                }
                else
                {
                    e.c = std::make_unique<sk::ui::ToggleRow> (p, it.param, it.label);
                    e.h = 22; e.adv = 26;
                }
                addAndMakeVisible (*e.c);
                entries.push_back (std::move (e));
            }
        }
        void resized() override
        {
            knob->setBounds (0, 0, getWidth(), 80);
            int y = 80;
            for (auto& e : entries) { e.c->setBounds (0, y, getWidth(), e.h); y += e.adv; }
        }
        sk::ui::Knob* dial() { return knob.get(); }
        sk::ui::Row* rowOf (int param) { for (auto& e : entries) if (e.param == param) return e.row; return nullptr; }

    private:
        struct Entry { int param = 0; std::unique_ptr<juce::Component> c; sk::ui::Row* row = nullptr; int h = 30, adv = 33; };
        std::unique_ptr<sk::ui::Knob> knob;
        std::vector<Entry> entries;
    };

    // The gear by the Realm list: the wormhole's exit, headphones, LFE send, lock randomness and reseed
    class ExtrasPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit ExtrasPanel (PortalProcessor& p)
            : proc (p), exitDir (p, pExitDir, "Exit Direction"), exitDist (p, pExitDist, "Exit Distance"),
              phones (p, p.headphonesParam(), "Headphones (Binaural)"), lfe (p, p.lfeParam(), "LFE Send"),
              lock (p, p.lockParam(), "Lock Randomness (repeatable)"), reseed ("RESEED")
        {
            reseed.onClick = [&p] { p.reroll(); };
            reseed.setTooltip ("Roll new random grains and flutter for the crossing.");
            for (juce::Component* c : all()) addAndMakeVisible (c);
            setSize (320, 10 + 26 * 5 + 28 + 10);
            timerCallback();
            startTimerHz (5);
        }
        void resized() override
        {
            int y = 10;
            for (juce::Component* c : all())
            {
                const bool last = c == &reseed;
                c->setBounds (10, y, getWidth() - 20, last ? 28 : 22);
                y += 26;
            }
        }
        void paint (juce::Graphics& g) override { g.fillAll (skc::bg); }

    private:
        std::array<juce::Component*, 6> all() { return { &exitDir, &exitDist, &phones, &lfe, &lock, &reseed }; }
        void timerCallback() override
        {
            const bool surround = proc.getOutputMode() >= 2;
            lfe.setDimmed (! surround, "5.1 / 7.1 only");
            phones.setAlpha (surround ? 0.4f : 1.0f);
            phones.setInterceptsMouseClicks (! surround, ! surround);
        }
        PortalProcessor& proc;
        sk::ui::Row exitDir, exitDist;
        sk::ui::ToggleRow phones;
        sk::ui::Row lfe;
        sk::ui::ToggleRow lock;
        sk::ui::TextButton reseed;
    };

    // The gear by the transition: its unit, what crosses, whether the sound loops, and starting with the host
    class TransitionPanel : public juce::Component
    {
    public:
        explicit TransitionPanel (PortalProcessor& p)
            : unit (p, pTUnit, "Length Unit"), source (p, pSource, "What Crosses"), loop (p, pSoundLoop, "Loop Sound"), host (p, pStartHost, "Start with Host")
        {
            for (juce::Component* c : { (juce::Component*) &unit, (juce::Component*) &source, (juce::Component*) &loop, (juce::Component*) &host })
                addAndMakeVisible (c);
            setSize (300, 10 + 34 * 2 + 26 * 2 + 10);
        }
        void resized() override
        {
            unit.setBounds (10, 10, getWidth() - 20, 30);
            source.setBounds (10, 44, getWidth() - 20, 30);
            loop.setBounds (10, 78, getWidth() - 20, 22);
            host.setBounds (10, 104, getWidth() - 20, 22);
        }
        void paint (juce::Graphics& g) override { g.fillAll (skc::bg); }
    private:
        ChoiceStep unit, source;
        sk::ui::ToggleRow loop, host;
    };
}

juce::AudioProcessorEditor* PortalTraits::createEditor (sk::SkProcessorBase& p)
{
    portalPalette();
    return sk::ui::makeEditor<PortalEditor> (static_cast<PortalProcessor&> (p));
}

//==============================================================================
PortalMap::PortalMap (PortalProcessor& p)
    : MapBase (p), typed (p),
      shot (p, "Portal", cmdCross, Dsp::kMaxSeconds, [this] (std::vector<float>& v)
      {
          // the render is always a transition of Your sound (or the built-in drone), by the length, curve and direction set here
          v[(size_t) pMode] = 4.0f; v[(size_t) pSource] = 1.0f; v[(size_t) pStartHost] = 0.0f;
          if (v[(size_t) pTUnit] > 0.5f)   // bars: the host tempo, written down as seconds (the render has no host)
          {
              const double bpm = haveView && view.bpm > 1.0f ? (double) view.bpm : 120.0;
              v[(size_t) pTLen] = (float) juce::jmin (50.0, transitionSeconds (v[(size_t) pTLen], 1, v[(size_t) pTBars], bpm));
              v[(size_t) pTUnit] = 0.0f;
          }
          v[(size_t) pRenderBin] = typed.getOutputMode() == (int) sk::OutMode::binaural ? 1.0f : 0.0f;   // (the file is stereo: headphones render binaural)
      })
{
    crossButton.onClick = [this] { typed.sendCommand (cmdCross); };
    armButton.onClick = [this] { typed.sendCommand (cmdArm); };
    armButton.setTooltip ("Arm, then play something on the track: it is recorded as your sound and crosses. Click again to cancel.");
    addAndMakeVisible (armButton);
    loadButton.onClick = [this] { browse(); };
    loadButton.setTooltip ("Load a sound file as your sound (or drop one anywhere on the map).");
    addAndMakeVisible (loadButton);
    droneButton.onClick = [this] { forget(); };
    droneButton.setTooltip ("Forget your sound and use the built-in drone.");
    addAndMakeVisible (droneButton);
    crossButton.setTooltip ("Cross the gate now: in Transition mode this plays the transition (length, curve and direction on the CROSSING page); in the other modes it teleports.");
    addAndMakeVisible (crossButton);
    shot.chip.readyText = "DRAG TRANSITION TO DAW";
    shot.chip.busyText = "OPENING THE GATE...";
    shot.chip.setTooltip ("Drag this onto a track in your DAW: Your sound (or the built-in drone) rendered through the gate with the transition. Right-click to save a copy.");
    addAndMakeVisible (shot.chip);
}

void PortalMap::resized()
{
    // plate coordinates (860 x 212). Left column: the sound card (see cardRect), LOAD and BUILT-IN DRONE under it.
    loadButton.setBounds (14, 57, 72, 22);
    droneButton.setBounds (90, 57, 116, 22);
    // right column (x 686 to 850): the scroll to drag out, then CROSS and ARM INPUT side by side
    shot.chip.setBounds (686, 138, 164, 24);
    crossButton.setBounds (686, 170, 79, 26);
    armButton.setBounds (771, 170, 79, 26);
}

// the arena is the middle of the plate; the transition curve and the Crossing bar stand to its right
juce::Rectangle<float> PortalMap::arenaRect() const { return { 214.0f, 4.0f, 260.0f, 204.0f }; }
juce::Rectangle<float> PortalMap::plotRect() const { return { 482.0f, 6.0f, 196.0f, 118.0f }; }

juce::String PortalMap::soundLabel() const { return shot.hasSound() ? shot.soundName() : juce::String ("Built-in drone"); }

// (a gentle curve, so the space near you gets more room)
juce::Point<float> PortalMap::toScreen (double x, double y) const
{
    const auto a = arenaRect();
    const auto c = a.getCentre();
    const float R = juce::jmin (a.getWidth(), a.getHeight()) * 0.5f - 8.0f;
    const double d = std::hypot (x, y);
    if (d < 1.0e-6) return c;
    const float r = R * (float) std::pow (std::min (d, kMaxM * 1.2) / kMaxM, 0.7);
    return { c.x + r * (float) (x / d), c.y - r * (float) (y / d) };
}

juce::Point<double> PortalMap::toWorld (juce::Point<float> p) const
{
    const auto a = arenaRect();
    const auto c = a.getCentre();
    const float R = juce::jmin (a.getWidth(), a.getHeight()) * 0.5f - 8.0f;
    const double dx = p.x - c.x, dy = c.y - p.y, r = std::hypot (dx, dy);
    if (r < 1.0e-6) return { 0.0, 0.0 };
    const double d = kMaxM * std::pow (r / R, 1.0 / 0.7);
    return { dx / r * d, dy / r * d };
}

juce::Point<float> PortalMap::gatePos() const
{
    const double d = param (pGateDist), a = param (pGateDir) * sk::pi / 180.0;
    return toScreen (d * std::sin (a), d * std::cos (a));
}

juce::Point<float> PortalMap::homePos() const
{
    const double d = param (pDist), a = param (pDir) * sk::pi / 180.0;
    return toScreen (d * std::sin (a), d * std::cos (a));
}

bool PortalMap::onPortal (juce::Point<float> p) const
{
    return p.getDistanceFrom (gatePos()) < 30.0f;
}

void PortalMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    shot.poll (view.memVersion);
    if (haveView) shot.pollCaptures (view.captures);
    errorAge += 1.0f / 30.0f;
    const int ast = armState();
    if (ast != lastArmState)
    {
        lastArmState = ast;
        armButton.setButtonText (ast == 2 ? "RECORDING" : (ast == 1 ? "DISARM" : "ARM INPUT"));
        armButton.setToggleState (ast != 0, juce::dontSendNotification);
    }
    // what the render depends on besides the parameters: the host tempo (Bars) and the headphones
    if (haveView)
    {
        const int out = typed.getOutputMode();
        const bool bars = param (pTUnit) > 0.5f;
        if (out != renderedOut || (bars && std::abs (view.bpm - renderedBpm) > 0.01f)) { renderedOut = out; renderedBpm = view.bpm; shot.touch(); }
    }
    for (int k = (int) trail.size() - 1; k > 0; --k) trail[(size_t) k] = trail[(size_t) (k - 1)];
    trail[0] = toScreen (view.x, view.y);
    trailN = juce::jmin ((int) trail.size(), trailN + 1);
}

void PortalMap::drawPortal (juce::Graphics& g, juce::Point<float> c, float r, int realm, float warp)
{
    const auto col = realmColour (realm);
    glow (g, c, r * 1.6f, col, 0.18f + 0.4f * warp);
    // the gate: a standing ring of old stones
    for (int i = 0; i < 12; ++i)
    {
        const float a = (float) i / 12.0f * juce::MathConstants<float>::twoPi;
        const auto p = juce::Point<float> (c.x + std::cos (a) * r, c.y + std::sin (a) * r * 0.92f);
        g.setColour (skc::bg);
        g.fillRect (p.x - 3.5f, p.y - 3.5f, 7.0f, 7.0f);
        g.setColour (skc::text.withAlpha (0.8f));
        g.drawRect (p.x - 3.5f, p.y - 3.5f, 7.0f, 7.0f, 1.0f);
    }
    // the swirl inside
    g.setColour (col.withAlpha (0.75f));
    for (int arm = 0; arm < 3; ++arm)
    {
        juce::Path s;
        for (int i = 0; i <= 30; ++i)
        {
            const float t = (float) i / 30.0f;
            const float a = (float) time * (realm == 4 ? -0.8f : 1.1f) + (float) arm * 2.094f + t * 5.0f;
            const float rr = r * 0.82f * (1.0f - t);
            const auto q = juce::Point<float> (c.x + std::cos (a) * rr, c.y + std::sin (a) * rr * 0.92f);
            if (i == 0) s.startNewSubPath (q); else s.lineTo (q);
        }
        g.strokePath (s, juce::PathStrokeType (1.2f));
    }
    g.setColour (skc::dim);
    g.setFont (skc::sans (9.0f, true));
    g.drawText (juce::String (kRealms[realm]).toUpperCase(), juce::Rectangle<float> (c.x - 60.0f, c.y + r + 6.0f, 120.0f, 12.0f), juce::Justification::centred, false);
}

void PortalMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g, 30.0f, 0.03f);
    const auto arena = arenaRect();
    const auto c = arena.getCentre();
    const int realm = juce::jlimit (0, 4, (int) std::lround (param (pRealm)));
    const int mode = juce::jlimit (0, 4, (int) std::lround (param (pMode)));
    const auto col = realmColour (realm);

    // everything on the field stays inside it
    g.saveState();
    g.reduceClipRegion (arena.toNearestInt());

    for (float m : { 2.0f, 5.0f, 10.0f, 20.0f })
    {
        const float r = toScreen (0.0, m).getDistanceFrom (c);
        dashedRing (g, c, r, 0.16f);
        ringLabel (g, { c.x + r * 0.71f + 3.0f, c.y - r * 0.71f }, juce::String ((int) m) + " m");
    }

    const auto gate = gatePos(), home = homePos();
    const float gateR = 22.0f;

    // Orbit: the ring it spins on; and the way across: home to the gate
    if (std::lround (param (pOrbit)) != 0)
        dashedRing (g, c, toScreen (0.0, param (pDist)).getDistanceFrom (c), 0.5f);
    {
        juce::Path way, dashed;
        way.startNewSubPath (home);
        way.lineTo (gate);
        const float dashes[] = { 4.0f, 5.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, way, dashes, 2);
        g.setColour (col.withAlpha (mode == 1 || mode >= 2 || param (pCrossing) > 0.5f ? 0.5f : 0.15f));
        g.fillPath (dashed);
    }

    drawPortal (g, gate, gateR, realm, view.warp);
    drawListener (g, c, 0.0f, "YOU");

    // the sound and its trail
    const bool hidden = view.tpState == 2 || (view.trActive && view.trLeg == 1 && mode == 4);
    if (trailN > 1 && ! hidden)
        for (int k = trailN - 1; k > 0; --k)
        {
            const float u = 1.0f - (float) k / (float) trail.size();
            g.setColour (skc::text.interpolatedWith (col, view.warp).withAlpha (0.35f * u));
            g.drawLine (juce::Line<float> (trail[(size_t) k], trail[(size_t) (k - 1)]), 1.0f + 4.0f * u);
        }
    const auto s = toScreen (view.x, view.y);
    if (! hidden)
    {
        glow (g, s, 16.0f + 18.0f * view.level, view.warp > 0.05f ? col : skc::brass, 0.3f + 0.5f * view.level);
        g.setColour (skc::spark.interpolatedWith (col, view.warp));
        g.fillEllipse (s.x - 6.0f, s.y - 6.0f, 12.0f, 12.0f);
        g.setColour (skc::bg);
        g.drawEllipse (s.x - 6.0f, s.y - 6.0f, 12.0f, 12.0f, 1.2f);
        if (s.getDistanceFrom (home) > 9.0f)   // where it would rest: home
        {
            g.setColour (skc::dim);
            g.drawEllipse (home.x - 7.0f, home.y - 7.0f, 14.0f, 14.0f, 1.0f);
            g.drawLine (home.x - 10.0f, home.y, home.x + 10.0f, home.y, 0.8f);
            g.drawLine (home.x, home.y - 10.0f, home.x, home.y + 10.0f, 0.8f);
        }
        const float h = (float) param (pHeight);
        if (std::abs (h) > 2.0f)   // a stem shows its height
        {
            g.setColour (skc::dim);
            g.drawLine (s.x, s.y + 7.0f, s.x, s.y + 7.0f + h * 0.25f, 1.0f);
        }
    }
    else
    {
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.0f, true));
        g.drawText ("ON THE OTHER SIDE", juce::Rectangle<float> (gate.x - 70.0f, gate.y - gateR - 20.0f, 140.0f, 12.0f), juce::Justification::centred, false);
    }

    static const char* hints[5] = { "Drag the sound or the gate", "Loop: through the gate and back",
                                    "CROSS: pull in, hold, throw back", "Every hit teleports the sound",
                                    "CROSS plays the curve" };
    if (errorAge < 4.0f)
        infoBox (g, { arena.getX() + 4.0f, arena.getY() + 4.0f, 252.0f, 20.0f }, error, false);
    else
        infoBox (g, { arena.getX() + 4.0f, arena.getBottom() - 24.0f, 252.0f, 20.0f }, hints[mode], false);
    g.restoreState();

    // the transition: Crossing against time, with a playhead while it runs
    drawTransition (g, plotRect(), col);

    // Crossing: how far across you are, right now
    {
        const auto pr = plotRect();
        const juce::Rectangle<float> bar (pr.getX(), 152.0f, pr.getWidth(), 6.0f);
        const float cx = juce::jlimit (0.0f, 1.0f, haveView ? view.cross : (float) param (pCrossing) / 100.0f);
        g.setColour (skc::border);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (col);
        g.fillRoundedRectangle (bar.withWidth (juce::jmax (6.0f, bar.getWidth() * cx)), 3.0f);
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.0f, true));
        g.drawText ("OUR WORLD", juce::Rectangle<float> (bar.getX(), bar.getY() - 15.0f, 70.0f, 12.0f), juce::Justification::centredLeft, false);
        g.drawText (juce::String (kRealms[realm]).toUpperCase(), juce::Rectangle<float> (bar.getRight() - 70.0f, bar.getY() - 15.0f, 70.0f, 12.0f), juce::Justification::centredRight, false);
        g.drawText (juce::String ((int) std::lround (cx * 100.0f)) + " %", juce::Rectangle<float> (bar.getCentreX() - 30.0f, bar.getY() - 15.0f, 60.0f, 12.0f), juce::Justification::centred, false);

        // where the sound and the gate stand, exactly
        g.setFont (skc::sans (10.5f));
        g.setColour (skc::dim);
        g.drawText ("SOUND", juce::Rectangle<float> (bar.getX(), 168.0f, 46.0f, 14.0f), juce::Justification::centredLeft, false);
        g.drawText ("GATE", juce::Rectangle<float> (bar.getX(), 186.0f, 46.0f, 14.0f), juce::Justification::centredLeft, false);
        g.setColour (skc::text);
        g.drawText (juce::String (param (pDist), 1) + " m at " + juce::String ((int) std::lround (param (pDir))) + " deg",
                    juce::Rectangle<float> (bar.getX() + 46.0f, 168.0f, 130.0f, 14.0f), juce::Justification::centredLeft, false);
        g.drawText (juce::String (param (pGateDist), 1) + " m at " + juce::String ((int) std::lround (param (pGateDir))) + " deg",
                    juce::Rectangle<float> (bar.getX() + 46.0f, 186.0f, 100.0f, 14.0f), juce::Justification::centredLeft, false);
    }

    // the sound card (waveform, drop a file or click), and the recording status when armed
    sk::render::drawSoundCard (g, cardRect(), shot.wave(), shot.soundName(), shot.soundSeconds(), shot.hasSound(), cardHover, dropping, "Built-in drone");
    if (shot.hasSound())
    {
        const auto x = cardRect().removeFromRight (18.0f).removeFromTop (18.0f).reduced (4.0f);
        g.setColour (cardHover ? skc::text : skc::dim);
        g.drawLine (x.getX(), x.getY(), x.getRight(), x.getBottom(), 1.3f);
        g.drawLine (x.getRight(), x.getY(), x.getX(), x.getBottom(), 1.3f);
    }
    if (view.armed || view.recording)
    {
        const float al = 0.5f + 0.5f * std::sin ((float) time * 6.0f);
        const auto cr = cardRect();
        const auto lr = cr.reduced (2.0f).removeFromBottom (18.0f);
        g.setColour (skc::bg);
        g.fillRect (lr);
        g.setColour (skc::rust.withAlpha (0.4f + 0.6f * al));
        g.fillEllipse (lr.getX() + 6.0f, lr.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (skc::text);
        g.setFont (skc::sans (10.5f, true));
        g.drawFittedText (view.recording ? "RECORDING" : "ARMED: PLAY ON THE TRACK", lr.withTrimmedLeft (20.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        if (view.recording)
        {
            g.setColour (skc::rust.withAlpha (0.8f));
            g.fillRect (cr.getX(), cr.getBottom() + 2.0f, cr.getWidth() * view.recProgress, 2.0f);
        }
    }
    endClip (g);

    if (dropping)
    {
        g.setColour (skc::alert.withAlpha (0.08f));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);
    }
}

// Crossing against time for the chosen length, curve and direction (what CROSS plays and the drag-out chip renders).
void PortalMap::drawTransition (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col)
{
    const int mode = juce::jlimit (0, 4, (int) std::lround (param (pMode)));
    const int unit = param (pTUnit) > 0.5f ? 1 : 0;
    const int curve = juce::jlimit (0, 4, (int) std::lround (param (pTCurve)));
    const int dir = juce::jlimit (0, 2, (int) std::lround (param (pTDir)));
    const double bpm = haveView && view.bpm > 1.0f ? (double) view.bpm : 120.0;
    const double lenS = transitionSeconds (param (pTLen), unit, std::round (param (pTBars)), bpm);
    const double holdF = transitionHoldFrac (param (pHold), lenS);
    const bool live = mode == 4;
    const float ia = live ? 1.0f : 0.5f;   // (outside Transition mode it only shows what the drag-out chip renders)

    g.setColour (skc::bg.withAlpha (0.8f));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (skc::border);
    g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);

    const auto plot = r.reduced (9.0f, 6.0f).withTrimmedBottom (26.0f);
    const auto xAt = [&] (double u) { return plot.getX() + (float) u * plot.getWidth(); };
    const auto yAt = [&] (double s) { return plot.getBottom() - (float) s * plot.getHeight(); };

    // our world (0) and the far side (1)
    g.setColour (skc::dim.withAlpha (0.35f * ia));
    for (double lv : { 0.0, 1.0 })
        for (float x = plot.getX(); x < plot.getRight(); x += 6.0f)
            g.drawLine (x, yAt (lv), juce::jmin (plot.getRight(), x + 3.0f), yAt (lv), 1.0f);

    juce::Path line, fill;
    constexpr int N = 64;
    for (int i = 0; i <= N; ++i)
    {
        const double u = (double) i / N, s = transitionShape (dir, curve, u, holdF).s;
        const juce::Point<float> pt (xAt (u), yAt (s));
        if (i == 0) { line.startNewSubPath (pt); fill.startNewSubPath (pt.x, plot.getBottom()); fill.lineTo (pt); }
        else { line.lineTo (pt); fill.lineTo (pt); }
    }
    fill.lineTo (xAt (1.0), plot.getBottom());
    fill.closeSubPath();
    g.setColour (col.withAlpha (0.14f * ia));
    g.fillPath (fill);
    g.setColour (col.withAlpha (0.95f * ia));
    g.strokePath (line, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved));

    // the playhead
    if (view.trActive && live)
    {
        const double u = juce::jlimit (0.0, 1.0, (double) view.trU), s = transitionShape (dir, curve, u, holdF).s;
        g.setColour (skc::spark);
        g.fillRect (xAt (u) - 1.0f, plot.getY() - 2.0f, 2.0f, plot.getHeight() + 4.0f);
        glow (g, { xAt (u), yAt (s) }, 10.0f, skc::spark, 0.6f);
        g.fillEllipse (xAt (u) - 3.0f, yAt (s) - 3.0f, 6.0f, 6.0f);
    }

    g.setFont (skc::sans (9.0f, true));
    g.setColour (skc::dim);
    const juce::String lenText = unit == 1 ? juce::String ((int) std::lround (param (pTBars))) + (std::lround (param (pTBars)) == 1 ? " bar  (" : " bars  (") + juce::String (lenS, 1) + " s)"
                                           : juce::String (lenS, 1) + " s";
    auto labs = r.reduced (9.0f, 0.0f).removeFromBottom (27.0f);
    g.drawText (lenText, labs.removeFromTop (13.0f), juce::Justification::centredLeft, false);
    static const char* dirs[3] = { "TO", "BACK", "THERE AND BACK" };
    g.drawText (juce::String (kCurves[curve]).toUpperCase() + "  -  " + dirs[dir], labs, juce::Justification::centredLeft, false);
}

void PortalMap::mouseDown (const juce::MouseEvent& e)
{
    if (cardRect().contains (e.position))
    {
        const auto x = cardRect().removeFromRight (18.0f).removeFromTop (18.0f);
        if (shot.hasSound() && x.contains (e.position)) forget();
        else browse();
        return;
    }
    if (! arenaRect().contains (e.position)) return;
    if (onPortal (e.position))
    {
        dragging = dragGate;
        dragBegin (pGateDist, pGateDir);
    }
    else
    {
        dragging = dragSource;
        dragBegin (pDist, pDir);
    }
    mouseDrag (e);
}

void PortalMap::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging == dragNone) return;
    const auto w = toWorld (e.position);
    const float d = (float) std::hypot (w.x, w.y), a = (float) (std::atan2 (w.x, w.y) * 180.0 / sk::pi);
    if (dragging == dragGate) { dragSet (pGateDist, d); dragSet (pGateDir, a); }
    else                      { dragSet (pDist, d); dragSet (pDir, a); }
}

void PortalMap::mouseUp (const juce::MouseEvent&) { if (dragging != dragNone) dragEnd(); dragging = dragNone; }

void PortalMap::mouseMove (const juce::MouseEvent& e)
{
    const bool h = cardRect().contains (e.position);
    if (h != cardHover) { cardHover = h; repaint(); }
    setMouseCursor (h ? juce::MouseCursor::PointingHandCursor
                      : (! arenaRect().contains (e.position) ? juce::MouseCursor::NormalCursor
                         : (onPortal (e.position) ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor)));
}

void PortalMap::mouseExit (const juce::MouseEvent&) { cardHover = false; repaint(); }

//==============================================================================
void PortalMap::browse()
{
    shot.browse ([safe = juce::Component::SafePointer<PortalMap> (this)] (const juce::String& err)
    {
        if (safe != nullptr && err.isNotEmpty()) safe->showError (err);
    });
}

void PortalMap::forget() { shot.forget(); repaint(); }

bool PortalMap::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void PortalMap::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f))
        {
            juce::String err;
            if (! shot.load (juce::File (f), err)) showError (err);
            break;
        }
    repaint();
}

void PortalMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! arenaRect().contains (e.position)) return;
    if (onPortal (e.position)) resetParams ({ pGateDist, pGateDir });
    else resetParams ({ pDist, pDir });
}

//==============================================================================
PortalEditor::PortalEditor (PortalProcessor& p)
    : Editor (p, { "Por", "tal", "cross from our world into another",
                   "PORTAL", "SPATIAL PANNER", { "PORTAL" }, sk::ui::Emblem::portal, 3, "BOOK II", 2, 6 }),
      typed (p), map (p)
{
    setMap (map);

    // ---- the plate (860 x 212): Mode and Realm as lists, gears in the corners
    auto list = [this] (int param, juce::Rectangle<int> r)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, param, 1);
        cg->setListStyle (true);
        plate (std::move (cg), r);
    };
    plate (std::make_unique<Caption> ("MODE"),  { 18, 84, 150, 18 });
    list (pMode, { 14, 102, 192, 105 });
    plate (std::make_unique<Caption> ("REALM"), { 690, 6, 130, 18 });
    list (pRealm, { 686, 24, 164, 105 });
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("More: where the wormhole lets the sound out (exit direction and distance), headphones (binaural), LFE send, lock randomness and RESEED.");
        gear->onClick = [this] { openExtras (false); };
        gearA = plate (std::move (gear), { 830, 5, 22, 22 });
    }
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("The transition's options: Length Unit (seconds or bars), what crosses (the input or your sound), Loop Sound and Start with Host.");
        gear->onClick = [this] { openExtras (true); };
        gearB = plate (std::move (gear), { 654, 180, 22, 22 });
    }

    // ---- the row of six cards (78 px header and picture, a 181 px body, a 46 px foot)
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto realm = [this] { return realmColour ((int) std::lround (typed.getParam (pRealm))); };
    using K = CardBody::Kind;
    auto body = [this] (int dialParam, const juce::String& dialLabel, std::vector<CardBody::Item> items)
    {
        return custom (0, std::make_unique<CardBody> (proc, dialParam, dialLabel, std::move (items)), 181);
    };

    wideCard (0, "THE SOUND", "where it stands", [pv] (juce::Graphics& g, juce::Rectangle<float> r) { artSound (g, r, pv); });
    body (pDist, "Distance", { { pDir, "Direction", K::slider, {} }, { pHeight, "Height", K::slider, {} }, { pRoom, "Our World", K::slider, {} } });

    wideCard (0, "THE GATE", "what it opens", [pv, realm] (juce::Graphics& g, juce::Rectangle<float> r) { artGate (g, r, realm(), pv); });
    body (pCrossing, "Crossing", { { pGateDir, "Gate Direction", K::slider, {} }, { pGateDist, "Gate Distance", K::slider, {} }, { pWarp, "Warp", K::slider, {} } });

    wideCard (0, "THE ORBIT", "round about you", [pv] (juce::Graphics& g, juce::Rectangle<float> r) { artOrbit (g, r, pv); });
    {
        auto* b = body (pOrbit, "Orbit", { { pRate, "Loop Time", K::slider, {} }, { pSync, "Tempo Sync", K::stepper, {} }, { pDoppler, "Doppler", K::toggle, {} } });
        rateRow = b->rowOf (pRate);
    }

    wideCard (0, "THE PASSAGE", "the crossing's voice", [pv, realm] (juce::Graphics& g, juce::Rectangle<float> r) { artPassage (g, r, realm(), pv); });
    {
        auto* b = body (pWorm, "Wormhole", { { pRise, "Crossing Sound", K::slider, {} }, { pPull, "Pull Time", K::slider, {} }, { pHold, "Time Inside", K::slider, {} } });
        holdRow = b->rowOf (pHold);
    }

    wideCard (0, "THE CROSSING", "one way over", [pv, realm] (juce::Graphics& g, juce::Rectangle<float> r) { artCrossing (g, r, realm(), pv); });
    {
        auto* b = body (pTLen, "Length", { { pTCurve, "Curve", K::stepper, {} },
                                           { pTDir, "Direction", K::stepper, { "To the far side", "Back to ours", "There and back" } },
                                           { pTBars, "Bars", K::slider, {} } });
        lenDial = b->dial();
        barsRow = b->rowOf (pTBars);
    }

    wideCard (0, "THE SEAL", "what leaves", [pv] (juce::Graphics& g, juce::Rectangle<float> r) { artSeal (g, r, pv); });
    body (pOutput, "Output", { { pCeiling, "Ceiling", K::slider, {} }, { pWidth, "Width", K::slider, {} } });

    finish();
}

void PortalEditor::openExtras (bool transition)
{
    auto* g = transition ? gearB : gearA;
    if (g == nullptr) return;
    if (transition) juce::CallOutBox::launchAsynchronously (std::make_unique<TransitionPanel> (typed), g->getBounds(), this);
    else            juce::CallOutBox::launchAsynchronously (std::make_unique<ExtrasPanel> (typed), g->getBounds(), this);
}

void PortalEditor::tick()
{
    const long mode = std::lround (proc.getParam (pMode));
    const bool bars = proc.getParam (pTUnit) > 0.5f;
    const long dir = std::lround (proc.getParam (pTDir));
    if (rateRow != nullptr) rateRow->setDimmed (mode != 1 && std::lround (proc.getParam (pOrbit)) == 0, "needs Orbit");
    if (barsRow != nullptr) barsRow->setDimmed (! bars, "in seconds");
    if (holdRow != nullptr) holdRow->setDimmed (mode == 4 ? dir != 2 : mode < 2, mode == 4 ? "There and back" : "needs Teleport");
    if (lenDial != nullptr) lenDial->setAlpha (bars ? 0.4f : 1.0f);   // (Length Unit is Bars: the Bars row sets the length)
}

void PortalEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("MODE");  values.add (fmt (pMode));
    labels.add ("REALM"); values.add (fmt (pRealm));
    labels.add ("SOUND"); values.add (map.soundLabel().substring (0, 14));
    Dsp::View v;
    const bool have = typed.copyView (v);
    rightLabel = "CROSSING";
    rightValue = have ? juce::String ((int) std::lround (v.cross * 100.0f)) + " %" : juce::String ("-");
}
