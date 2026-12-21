#include "BlinkstepEditor.h"
#include "SkCard.h"
#include <algorithm>
#include <cmath>

using namespace bks;

// Blinkstep 0.1: the wide Hand (frame 3), one page. The plate holds the room and the lists; five cards under it:
// I THE STUTTER (the gate's rows in the same places in Gate mode), II THE PATH, III SHAPE, IV GAME TAKES, V OUTPUT.

namespace
{
    void blinkstepPalette()
    {
        skc::grimoireAccent() = { juce::Colour (0xff3fd1c4), juce::Colour (0xffd8f3ee), juce::Colour (0xff7fa6a2), juce::Colour (0xff0e1718) };
        auto& P = sk::rite::pal();   // the export chip
        P.bg = juce::Colour (0xff0e1718); P.panel = juce::Colour (0xff132022); P.line = juce::Colour (0xff2c4446);
        P.ink = juce::Colour (0xffd8f3ee); P.dim = juce::Colour (0xff7fa6a2);
        P.accent = juce::Colour (0xff3fd1c4); P.accent2 = juce::Colour (0xffd8f3ee); P.glow = juce::Colour (0xff6ff0e2);
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.1f); }

    using PV = std::function<float (int)>;

    class Caption : public juce::Component
    {
    public:
        explicit Caption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (skc::brass);
            g.setFont (captionFont());
            g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
        }
    private:
        juce::String text;
    };

    // card I: the repeats (shorter with Roll, quieter with Fade), or the gate's steps with the one playing lit
    void artStutter (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float x0 = r.getX() + 10.0f, w = r.getWidth() - 20.0f, base = r.getBottom() - 8.0f, hgt = r.getHeight() - 18.0f;
        if (juce::roundToInt (pv (pMode)) == mGate)
        {
            const int n = v != nullptr ? juce::jmax (1, v->steps) : kStepsCount[juce::jlimit (0, 3, juce::roundToInt (pv (pSteps)))];
            const float sw = w / (float) n;
            for (int i = 0; i < n; ++i)
            {
                const bool on = v != nullptr ? ((v->mask >> i) & 1u) != 0 : Dsp::patternOn (juce::roundToInt (pv (pPattern)), i, n, 1);
                const bool now = v != nullptr && v->step == i;
                g.setColour (on ? skc::brass.withAlpha (now ? 1.0f : 0.6f) : skc::border.withAlpha (0.6f));
                const float h = on ? hgt * (0.4f + 0.6f * pv (pDepth) * 0.01f) : hgt * 0.15f;
                g.fillRoundedRectangle (x0 + i * sw + 1.0f, base - h, juce::jmax (1.5f, sw - 2.0f), h, 1.5f);
            }
            return;
        }
        const int n = juce::jlimit (2, 12, juce::roundToInt (pv (pRepeats)));
        const float roll = pv (pRoll) * 0.01f, fade = pv (pFade) * 0.01f;
        std::vector<float> lens;
        float tot = 0.0f;
        for (int i = 0; i < n; ++i) { const float u = (float) i / (float) (n - 1); const float l = std::pow (0.15f, roll * u); lens.push_back (l); tot += l; }
        float x = x0;
        const bool live = v != nullptr && v->active != 0;
        for (int i = 0; i < n; ++i)
        {
            const float u = (float) i / (float) (n - 1), bw = w * lens[(size_t) i] / tot, h = hgt * (1.0f - 0.8f * fade * u);
            g.setColour (skc::brass.withAlpha (live ? 0.95f : 0.6f));
            g.fillRoundedRectangle (x + 1.0f, base - h, juce::jmax (1.5f, bw - 2.0f), h, 2.0f);
            x += bw;
        }
    }

    // card II: the places the path visits, round a listener
    void artPath (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View*)
    {
        const auto c = r.getCentre().translated (0.0f, 4.0f);
        const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.42f, width = pv (pWidth) * 0.01f;
        g.setColour (skc::border.withAlpha (0.7f));
        g.drawEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, 1.0f);
        g.setColour (skc::text);
        g.fillEllipse (c.x - 2.5f, c.y - 2.5f, 5.0f, 5.0f);
        const int path = juce::roundToInt (pv (pPath));
        juce::Path line;
        for (int e = 0; e < 8; ++e)
        {
            const float u = (float) e / 7.0f;
            float az = 0.0f, d = 1.0f;
            switch (path)
            {
                case aPingPong: az = (e & 1) ? 90.0f : -90.0f; break;
                case aCircle:   az = -90.0f + 45.0f * (float) e; break;
                case aJump:     az = (float) ((e * 73) % 180 - 90); break;
                case aScatter:  az = (float) ((e * 131) % 340 - 170); d = 0.5f + 0.15f * (float) ((e * 7) % 7); break;
                case aSweep:    az = -90.0f + 180.0f * u; break;
                case aFlyBy:    az = -80.0f + 160.0f * u; d = 0.35f + 1.15f * std::abs (2.0f * u - 1.0f); break;
                default:        az = -90.0f + 60.0f * (float) e; d = 1.5f - 1.2f * u; break;
            }
            const float a = az * width * 3.14159f / 180.0f, dd = juce::jmin (1.2f, d) * rad;
            const juce::Point<float> q (c.x + std::sin (a) * dd, c.y - std::cos (a) * dd);
            if (e == 0) line.startNewSubPath (q); else line.lineTo (q);
            g.setColour (skc::brass.withAlpha (0.35f + 0.65f * u));
            g.fillEllipse (q.x - 3.0f, q.y - 3.0f, 6.0f, 6.0f);
        }
        g.setColour (skc::brass.withAlpha (0.35f));
        g.strokePath (line, juce::PathStrokeType (1.0f));
    }

    // card III: the Build curve (and where it is now), and the Follow level
    void artShape (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float x0 = r.getX() + 10.0f, w = r.getWidth() - 34.0f, base = r.getBottom() - 8.0f, hgt = r.getHeight() - 18.0f;
        const float b = pv (pBuild) * 0.01f;
        juce::Path p;
        for (int i = 0; i <= 30; ++i)
        {
            const float t = (float) i / 30.0f, y = base - hgt * (0.15f + 0.85f * b * std::pow (t, 1.5f * std::pow (2.0f, pv (pBuildCurve) / 50.0f)));
            if (i == 0) p.startNewSubPath (x0, y); else p.lineTo (x0 + t * w, y);
        }
        g.setColour (skc::brass);
        g.strokePath (p, juce::PathStrokeType (1.8f));
        if (juce::roundToInt (pv (pBuildEnd)) == 1 && b > 0.0f)
        {
            g.setColour (skc::border);
            g.drawLine (x0 + w, base - hgt, x0 + w, base, 1.5f);
        }
        const float fol = v != nullptr ? v->follow : 0.0f;
        g.setColour (skc::border.withAlpha (0.6f));
        g.drawRect (x0 + w + 12.0f, base - hgt, 8.0f, hgt, 1.0f);
        g.setColour (skc::brass.withAlpha (pv (pFollow) > 0.0f ? 0.9f : 0.3f));
        g.fillRect (x0 + w + 12.0f, base - hgt * fol, 8.0f, hgt * fol);
    }

    // card IV: the takes as sheets, or the five steps of the Intensity Ladder
    void artTakes (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View*)
    {
        const float x0 = r.getX() + 12.0f, w = r.getWidth() - 24.0f, base = r.getBottom() - 8.0f, hgt = r.getHeight() - 18.0f;
        if (pv (pLadder) > 0.5f)
        {
            for (int i = 0; i < 5; ++i)
            {
                const float bw = w / 5.0f, h = hgt * (0.3f + 0.7f * (float) i / 4.0f);
                g.setColour (skc::brass.withAlpha (0.45f + 0.13f * (float) i));
                g.fillRoundedRectangle (x0 + i * bw + 2.0f, base - h, bw - 4.0f, h, 2.0f);
            }
            return;
        }
        const int n = juce::jlimit (1, 8, juce::roundToInt (pv (pTakes)));
        for (int i = n - 1; i >= 0; --i)
        {
            const juce::Rectangle<float> sh (x0 + 6.0f * (float) i, base - hgt + 3.0f * (float) i, hgt * 0.7f, hgt - 4.0f * (float) i);
            g.setColour (skc::panel);
            g.fillRoundedRectangle (sh, 2.0f);
            g.setColour (skc::brass.withAlpha (0.4f + 0.6f * (float) (n - i) / (float) n));
            g.drawRoundedRectangle (sh, 2.0f, 1.0f);
        }
        if (pv (pLoopLen) > 0.05f)
        {
            g.setColour (skc::brass);
            g.drawEllipse (r.getRight() - 30.0f, r.getY() + 8.0f, 16.0f, 16.0f, 1.5f);
        }
    }

    // card V: the dry and wet levels
    void artOutput (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float x0 = r.getX() + 14.0f, w = r.getWidth() - 28.0f, y = r.getCentreY();
        const float dry = pv (pDry) * 0.01f, wet = pv (pWet) * 0.01f;
        g.setColour (skc::border.withAlpha (0.7f));
        g.fillRoundedRectangle (x0, y - 10.0f, w * dry, 7.0f, 2.0f);
        g.setColour (skc::brass.withAlpha (v != nullptr && v->active != 0 ? 1.0f : 0.7f));
        g.fillRoundedRectangle (x0, y + 3.0f, w * wet, 7.0f, 2.0f);
    }
}

juce::AudioProcessorEditor* BlinkstepTraits::createEditor (sk::SkProcessorBase& p)
{
    blinkstepPalette();
    skc::useSoftSkin();
    return sk::ui::makeEditor<BlinkstepEditor> (static_cast<BlinkstepProcessor&> (p));
}

//==============================================================================
BlinkstepMap::BlinkstepMap (BlinkstepProcessor& p) : MapBase (p), typed (p) {}

void BlinkstepMap::tick()
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    for (auto& a : sparkAge) a = juce::jmin (1.0f, a + 0.04f);
    if (view.events != lastEvents)
    {
        const int fresh = juce::jlimit (0, Dsp::kEvents, view.events - lastEvents);
        for (int k = 0; k < fresh; ++k) sparkAge[(size_t) (((view.events - 1 - k) % Dsp::kEvents + Dsp::kEvents) % Dsp::kEvents)] = 0.0f;
        lastEvents = view.events;
    }
    if (messageTicks > 0 && --messageTicks == 0) message.clear();

    // ---- motion (30 Hz)
    animT += 1.0f / 30.0f;
    const bool moving = sk::motion::on();
    {
        const auto q = toPx (view.az, juce::jmin (1.6f, view.dist));
        trail[(size_t) trailHead] = q; trailHead = (trailHead + 1) % (int) trail.size(); trailCount = juce::jmin ((int) trail.size(), trailCount + 1);
    }
    if (moving)
    {
        if (view.events != lastEventsSeen)
        {
            const int fresh = juce::jlimit (0, Dsp::kEvents, view.events - lastEventsSeen);
            for (int k = 0; k < fresh; ++k)
            {
                const int ix = ((view.events - 1 - k) % Dsp::kEvents + Dsp::kEvents) % Dsp::kEvents;
                const auto q = toPx (view.evAz[(size_t) ix], juce::jmin (1.6f, view.evDist[(size_t) ix]));
                ripples.push_back ({ q.x, q.y, 0.0f, 1.0f });
                burst (q, 7, 38.0f);
                for (int p = 0; p < view.nPts; ++p)
                {
                    const auto pp = toPx (view.ptAz[(size_t) p] * juce::MathConstants<float>::pi / 180.0f, view.ptDist[(size_t) p]);
                    if (pp.getDistanceFrom (q) < 12.0f) ptPulse[(size_t) p] = 1.0f;
                }
            }
            lastEventsSeen = view.events;
        }
        if (view.mode == mGate && view.step != lastStepSeen)
        {
            if (lastStepSeen >= 0 && view.step >= 0 && view.step < 32) kick[(size_t) view.step] = 1.0f;
            lastStepSeen = view.step;
        }
        // the sweep follows the step, a little late, so it glides
        const float target = juce::MathConstants<float>::twoPi * (float) view.step / (float) juce::jmax (1, view.steps);
        float d = std::fmod (target - sweepAng + 3.0f * juce::MathConstants<float>::pi, juce::MathConstants<float>::twoPi) - juce::MathConstants<float>::pi;
        sweepAng += d * 0.35f;
        if (view.mode == mGate && view.gate > 0.5f && rnd() < 0.5f) burst (toPx (view.az, juce::jmin (1.6f, view.dist)), 1, 22.0f);
        if (rnd() < 0.015f && animT > 1.0f) ripples.push_back ({ kCx, kCy, 0.0f, 0.5f });   // a slow breath from the middle
        for (auto& k : kick) k *= 0.82f;
        for (auto& p : ptPulse) p *= 0.86f;
        for (auto& r : ripples) r.age += 0.045f * (r.big < 1.0f ? 0.5f : 1.0f);
        ripples.erase (std::remove_if (ripples.begin(), ripples.end(), [] (const Ripple& r) { return r.age >= 1.0f; }), ripples.end());
        for (auto& e : embers) { e.x += e.vx / 30.0f; e.y += e.vy / 30.0f; e.vx *= 0.93f; e.vy *= 0.93f; e.life -= 0.045f; }
        embers.erase (std::remove_if (embers.begin(), embers.end(), [] (const Ember& e) { return e.life <= 0.0f; }), embers.end());
        if (embers.size() > 160) embers.erase (embers.begin(), embers.begin() + 40);
    }
    repaint();
}

void BlinkstepMap::burst (juce::Point<float> p, int n, float speed)
{
    for (int i = 0; i < n; ++i)
    {
        const float a = rnd() * juce::MathConstants<float>::twoPi, s = speed * (0.3f + rnd());
        embers.push_back ({ p.x, p.y, std::sin (a) * s, -std::cos (a) * s, 1.0f, 1.0f + rnd() * 2.0f, rnd() });
    }
}

void BlinkstepMap::mouseMove (const juce::MouseEvent& e)
{
    hoverAt = e.position;
    const juce::Point<float> c (kCx, kCy);
    const auto d = e.position - c;
    if (view.mode == mGate && view.steps > 0 && std::hypot (d.x, d.y) < 1.65f * kR)
    {
        float turn = std::atan2 (d.x, -d.y) / juce::MathConstants<float>::twoPi; if (turn < 0.0f) turn += 1.0f;
        hoverStep = (float) ((int) std::floor (turn * (float) view.steps + 0.5f) % view.steps);
    }
    else hoverStep = -1.0f;
}

void BlinkstepMap::paint (juce::Graphics& g)
{
    beginClip (g);
    if (! card.isValid()) card = sk::card::makeCard (860, 212, juce::Colour (0xff07100f), juce::Colour (0xff2a8f86), 7121u);
    if (! skc::softPlate) g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));

    const juce::Point<float> c (kCx, kCy);
    const auto accent = skc::brass, light = skc::text, dim = skc::dim;

    {
        juce::ColourGradient grad (accent.withAlpha (0.05f + 0.25f * levelSm), c.x, c.y, accent.withAlpha (0.0f), c.x + 110.0f, c.y, true);
        g.setGradientFill (grad);
        g.fillEllipse (c.x - 110.0f, c.y - 110.0f, 220.0f, 220.0f);
    }
    g.setColour (skc::panel.withAlpha (0.8f));
    g.fillEllipse (c.x - 1.4f * kR, c.y - 1.4f * kR, 2.8f * kR, 2.8f * kR);
    for (float m : { 0.5f, 1.0f, 1.4f })
    {
        g.setColour (skc::border.withAlpha (m == 1.0f ? 0.9f : 0.45f));
        g.drawEllipse (c.x - m * kR, c.y - m * kR, m * kR * 2.0f, m * kR * 2.0f, 1.0f);
    }
    g.setColour (skc::border.withAlpha (0.5f));
    g.drawLine (c.x - 1.4f * kR, c.y, c.x + 1.4f * kR, c.y, 1.0f);
    g.drawLine (c.x, c.y - 1.4f * kR, c.x, c.y + 1.4f * kR, 1.0f);

    // Build: a ring that fills clockwise from the top
    if (view.build > 0.001f)
    {
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, 1.4f * kR + 5.0f, 1.4f * kR + 5.0f, 0.0f, 0.0f, juce::MathConstants<float>::twoPi * juce::jlimit (0.0f, 1.0f, view.build), true);
        g.setColour (accent.withAlpha (0.8f));
        g.strokePath (arc, juce::PathStrokeType (2.5f));
    }

    // ripples: a ring where each repeat landed; a slow breath from the middle
    for (const auto& r : ripples)
    {
        const bool breath = r.big < 1.0f;
        const float rad = breath ? r.age * 1.5f * kR : 4.0f + r.age * 36.0f;
        g.setColour (accent.withAlpha ((1.0f - r.age) * (breath ? 0.14f : 0.65f)));
        g.drawEllipse (r.x - rad, r.y - rad, rad * 2.0f, rad * 2.0f, breath ? 1.0f : 1.6f * (1.0f - r.age) + 0.4f);
    }

    // Gate mode: the pattern's steps round the room, the one playing lit
    if (view.mode == mGate && view.steps > 0)
    {
        for (int i = 0; i < view.steps; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / (float) view.steps;
            const auto q = juce::Point<float> (c.x + std::sin (a) * (1.4f * kR + 12.0f), c.y - std::cos (a) * (1.4f * kR + 12.0f));
            const bool on = ((view.mask >> i) & 1u) != 0, now = i == view.step;
            g.setColour (on ? accent.withAlpha (now ? 1.0f : 0.55f) : dim.withAlpha (0.3f));
            const float rr = now ? 3.5f : 2.2f;
            g.fillEllipse (q.x - rr, q.y - rr, rr * 2.0f, rr * 2.0f);
        }
    }

    // Gate mode: the rose. Each step is a spoke from the middle, as long as it is open (draw on it: drag round the room)
    if (view.mode == mGate && view.steps > 0)
    {
        const bool drawn = editKind == 2 || (view.stepLvl.size() > 0 && juce::roundToInt (typed.getParam (pPattern)) == gDrawn);
        const float r0 = 0.3f * kR, r1 = 1.4f * kR;
        // the sweep: a fan of light trailing the step that is playing
        if (sk::motion::on())
        {
            juce::Path fan; fan.startNewSubPath (c);
            for (int k = 0; k <= 10; ++k) { const float aa = sweepAng - 0.9f * (float) k / 10.0f; fan.lineTo (c.x + std::sin (aa) * r1, c.y - std::cos (aa) * r1); }
            fan.closeSubPath();
            juce::ColourGradient fg (accent.withAlpha (0.0f), c.x, c.y, accent.withAlpha (0.16f + 0.2f * levelSm), c.x + std::sin (sweepAng) * r1, c.y - std::cos (sweepAng) * r1, false);
            g.setGradientFill (fg); g.fillPath (fan);
        }
        for (int i = 0; i < view.steps; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / (float) view.steps;
            const float l = drawn ? (float) (editKind == 2 ? lvl[(size_t) i] : view.stepLvl[(size_t) i]) * 0.01f : (((view.mask >> i) & 1u) != 0 ? 1.0f : 0.0f);
            const bool now = i == view.step, hov = (int) hoverStep == i;
            const float kk = i < 32 ? kick[(size_t) i] : 0.0f;
            const float len = (r0 + (r1 - r0) * juce::jmax (0.04f, l)) * (1.0f + 0.14f * kk);
            g.setColour (accent.withAlpha (juce::jmin (1.0f, (now ? 0.95f : (l > 0.03f ? 0.4f : 0.12f)) + 0.35f * kk + (hov ? 0.3f : 0.0f))));
            const float wdt = juce::jlimit (1.5f, 5.5f, 2.0f * juce::MathConstants<float>::pi * len / (float) view.steps * 0.55f) * (1.0f + 0.5f * kk + (hov ? 0.4f : 0.0f));
            const juce::Point<float> tip (c.x + std::sin (a) * len, c.y - std::cos (a) * len);
            g.drawLine (c.x + std::sin (a) * r0, c.y - std::cos (a) * r0, tip.x, tip.y, wdt);
            if (l > 0.03f && (kk > 0.05f || hov))
            {
                const float gr = 5.0f + 9.0f * kk + (hov ? 4.0f : 0.0f);
                juce::ColourGradient gg (accent.withAlpha (0.65f), tip.x, tip.y, accent.withAlpha (0.0f), tip.x + gr, tip.y, true);
                g.setGradientFill (gg); g.fillEllipse (tip.x - gr, tip.y - gr, gr * 2.0f, gr * 2.0f);
            }
        }
    }

    // Path Drawn: the places you put, in order (1, 2, 3 ...); a faint line shows the way round
    if (view.mode != mGate || editKind == 1)
        if (juce::roundToInt (typed.getParam (pPath)) == aDrawn || editKind == 1)
        {
            const int n = editKind == 1 ? nPts : view.nPts;
            juce::Path way;
            for (int k = 0; k < n; ++k)
            {
                const float az = (editKind == 1 ? pAz[(size_t) k] : view.ptAz[(size_t) k]) * juce::MathConstants<float>::pi / 180.0f, d = editKind == 1 ? pDist[(size_t) k] : view.ptDist[(size_t) k];
                const auto q = toPx (az, d);
                if (k == 0) way.startNewSubPath (q); else way.lineTo (q);
            }
            if (n > 1) { g.setColour (accent.withAlpha (0.3f)); g.strokePath (way, juce::PathStrokeType (1.0f)); }
            for (int k = 0; k < n; ++k)
            {
                const float az = (editKind == 1 ? pAz[(size_t) k] : view.ptAz[(size_t) k]) * juce::MathConstants<float>::pi / 180.0f, d = editKind == 1 ? pDist[(size_t) k] : view.ptDist[(size_t) k];
                const auto q = toPx (az, d);
                const float pu = editKind == 1 || k >= 8 ? 0.0f : ptPulse[(size_t) k], rr = 6.5f * (1.0f + 0.5f * pu);
                if (pu > 0.05f) { juce::ColourGradient gg (accent.withAlpha (0.6f * pu), q.x, q.y, accent.withAlpha (0.0f), q.x + 18.0f, q.y, true); g.setGradientFill (gg); g.fillEllipse (q.x - 18.0f, q.y - 18.0f, 36.0f, 36.0f); }
                g.setColour (skc::panel); g.fillEllipse (q.x - rr, q.y - rr, rr * 2.0f, rr * 2.0f);
                g.setColour (accent); g.drawEllipse (q.x - rr, q.y - rr, rr * 2.0f, rr * 2.0f, 1.3f);
                g.setFont (skc::sans (9.0f)); g.setColour (light);
                g.drawText (juce::String (k + 1), juce::Rectangle<float> (q.x - 7.0f, q.y - 6.0f, 14.0f, 12.0f), juce::Justification::centred, false);
            }
        }

    // you
    g.setColour (light);
    juce::Path tri; tri.addTriangle (c.x, c.y - 7.0f, c.x - 5.0f, c.y + 5.0f, c.x + 5.0f, c.y + 5.0f);
    g.fillPath (tri);

    // sparks where the last repeats threw the sound
    for (int k = 0; k < Dsp::kEvents && k < view.events; ++k)
    {
        const float age = sparkAge[(size_t) k];
        if (age >= 1.0f) continue;
        const auto q = toPx (view.evAz[(size_t) k], juce::jmin (1.6f, view.evDist[(size_t) k]));
        const float gr = 6.0f + 10.0f * (1.0f - age);
        juce::ColourGradient grad (accent.withAlpha (0.7f * (1.0f - age)), q.x, q.y, accent.withAlpha (0.0f), q.x + gr, q.y, true);
        g.setGradientFill (grad);
        g.fillEllipse (q.x - gr, q.y - gr, gr * 2.0f, gr * 2.0f);
    }
    // the comet: where the sound has been, fading
    if (sk::motion::on() && trailCount > 2)
        for (int k = 0; k < trailCount; ++k)
        {
            const float u = (float) k / (float) trailCount;   // 0 oldest, 1 newest
            const auto q = trail[(size_t) ((trailHead - trailCount + k + (int) trail.size() * 2) % (int) trail.size())];
            g.setColour (accent.withAlpha (u * u * (0.1f + 0.4f * levelSm)));
            const float rr = 1.0f + 4.5f * u * (0.6f + levelSm);
            g.fillEllipse (q.x - rr, q.y - rr, rr * 2.0f, rr * 2.0f);
        }

    // the sound now
    {
        const auto q = toPx (view.az, juce::jmin (1.6f, view.dist));
        const bool live = view.active != 0 || view.mode == mGate;
        const float gr = 10.0f + 10.0f * levelSm;
        juce::ColourGradient grad (accent.withAlpha (live ? 0.4f + 0.4f * levelSm : 0.15f), q.x, q.y, accent.withAlpha (0.0f), q.x + gr, q.y, true);
        g.setGradientFill (grad);
        g.fillEllipse (q.x - gr, q.y - gr, gr * 2.0f, gr * 2.0f);
        g.setColour (live ? light : dim);
        g.fillEllipse (q.x - 3.5f, q.y - 3.5f, 7.0f, 7.0f);
    }

    for (const auto& e : embers)
    {
        g.setColour (juce::Colour::fromHSV (0.5f + 0.12f * e.hue, 0.5f, 1.0f, e.life * 0.8f));
        g.fillEllipse (e.x - e.size * 0.5f, e.y - e.size * 0.5f, e.size, e.size);
    }

    if (dropping)
    {
        g.setColour (accent.withAlpha (0.8f));
        g.drawEllipse (c.x - 1.4f * kR - 3.0f, c.y - 1.4f * kR - 3.0f, 2.8f * kR + 6.0f, 2.8f * kR + 6.0f, 2.0f);
    }
    if (message.isEmpty() && haveView && view.autoOn)
    {
        juce::String s = "HANDS OFF  ";
        if (! view.autoHeard) s << "listening...";
        else
        {
            static const char* const trig[5] = { "on the grid", "free", "on hits", "MIDI", "by hand" };
            s << "hears " << juce::String (view.aBusy, 1) << " hits/s" << (view.autoRise ? ", rising" : "") << "  -  ";
            if (view.mode == mGate) s << kPatternNames[juce::jlimit (0, 6, view.aPattern)] << " at " << kRateNames[juce::jlimit (0, 7, view.aRate)];
            else s << trig[juce::jlimit (0, 4, view.aTrig)] << ", slice " << kSliceNames[juce::jlimit (0, 8, view.aSlice)];
            s << ", " << kPathNames[juce::jlimit (0, 7, view.aPath)];
            if (view.aBuild > 0.0f) s << ", build " << juce::String (view.aBuildT, 1) << " s";
        }
        const float pulse = 0.65f + 0.35f * std::sin (animT * 4.0f);
        g.setFont (skc::sans (9.5f)); g.setColour (accent.withAlpha (view.autoHeard ? 0.9f : pulse));
        g.drawText (s, juce::Rectangle<float> (c.x - 230.0f, 196.0f, 460.0f, 13.0f), juce::Justification::centred, true);
    }
    else if (message.isEmpty() && view.mode == mGate && haveView)
    {
        g.setFont (skc::sans (9.5f)); g.setColour (dim.withAlpha (0.8f));
        g.drawText ("drag round the room to draw the steps (right-drag closes them, double-click resets)", juce::Rectangle<float> (c.x - 190.0f, 196.0f, 380.0f, 13.0f), juce::Justification::centred, true);
    }
    else if (message.isEmpty() && haveView)
    {
        g.setFont (skc::sans (9.5f)); g.setColour (dim.withAlpha (0.8f));
        g.drawText ("click the room to draw the path (drag moves a place, right-click removes it, double-click clears)", juce::Rectangle<float> (c.x - 200.0f, 196.0f, 400.0f, 13.0f), juce::Justification::centred, true);
    }
    if (message.isNotEmpty())
    {
        g.setFont (skc::sans (9.5f));
        g.setColour (dim);
        g.drawText (message, juce::Rectangle<float> (c.x - 150.0f, 196.0f, 300.0f, 13.0f), juce::Justification::centred, true);
    }
}

std::string BlinkstepMap::drawnText() const
{
    std::string s = "bks1;";
    for (int i = 0; i < Dsp::kMaxSteps; ++i) { s += std::to_string ((int) view.stepLvl[(size_t) i]); s += ','; }
    s += ';'; s += std::to_string (view.nPts); s += ';';
    for (int i = 0; i < view.nPts; ++i) { s += std::to_string ((int) std::lround (view.ptAz[(size_t) i] * 10.0f)); s += ':'; s += std::to_string ((int) std::lround (view.ptDist[(size_t) i] * 100.0f)); s += ','; }
    return s;
}

int BlinkstepMap::nearestPoint (juce::Point<float> p, float within) const
{
    int best = -1; float bd = within;
    for (int k = 0; k < nPts; ++k)
    {
        const float d = toPx (pAz[(size_t) k] * juce::MathConstants<float>::pi / 180.0f, pDist[(size_t) k]).getDistanceFrom (p);
        if (d < bd) { bd = d; best = k; }
    }
    return best;
}

void BlinkstepMap::pathEdit (const juce::MouseEvent& e, bool down)
{
    const juce::Point<float> c (kCx, kCy);
    const auto d = e.position - c;
    const float dist = juce::jlimit (0.15f, 1.6f, std::hypot (d.x, d.y) / kR);
    const float az = std::atan2 (d.x, -d.y) * 180.0f / juce::MathConstants<float>::pi;
    auto send = [this] (int k) { typed.postEvent (Dsp::evPathPoint, (float) k, pAz[(size_t) k], pDist[(size_t) k]); };
    if (down)
    {
        nPts = view.nPts; pAz = view.ptAz; pDist = view.ptDist; editKind = 1;
        const int hit = nearestPoint (e.position, 11.0f);
        if (e.mods.isPopupMenu())
        {
            if (hit >= 0)
            {
                for (int k = hit; k + 1 < nPts; ++k) { pAz[(size_t) k] = pAz[(size_t) (k + 1)]; pDist[(size_t) k] = pDist[(size_t) (k + 1)]; send (k); }
                --nPts; typed.postEvent (Dsp::evPathCount, (float) nPts);
            }
            dragPt = -1; return;
        }
        if (hit >= 0) dragPt = hit;
        else if (nPts < Dsp::kMaxPts)
        {
            dragPt = nPts++; pAz[(size_t) dragPt] = az; pDist[(size_t) dragPt] = dist;
            send (dragPt); typed.postEvent (Dsp::evPathCount, (float) nPts);
            ripples.push_back ({ e.position.x, e.position.y, 0.0f, 1.0f }); burst (e.position, 14, 60.0f);
        }
        else dragPt = -1;
        if (setParam && juce::roundToInt (typed.getParam (pPath)) != aDrawn) setParam (pPath, (float) aDrawn);
    }
    else if (dragPt >= 0)
    {
        pAz[(size_t) dragPt] = az; pDist[(size_t) dragPt] = dist; send (dragPt);
    }
    repaint();
}

// Gate mode: the angle picks the step, the distance from the middle sets how open it is
void BlinkstepMap::roseEdit (juce::Point<float> p, bool rest)
{
    const juce::Point<float> c (kCx, kCy);
    const auto d = p - c;
    const int n = juce::jmax (1, view.steps);
    float turn = std::atan2 (d.x, -d.y) / juce::MathConstants<float>::twoPi; if (turn < 0.0f) turn += 1.0f;
    const int step = (int) std::floor (turn * (float) n + 0.5f) % n;
    const float level = rest ? 0.0f : juce::jlimit (0.0f, 1.0f, (std::hypot (d.x, d.y) - 0.3f * kR) / (1.1f * kR));
    auto put = [&] (int i) { lvl[(size_t) i] = (std::uint8_t) juce::roundToInt (level * 100.0f); typed.postEvent (Dsp::evStepLevel, (float) i, level); };
    if (lastStep >= 0 && lastStep != step)
    {
        // a quick drag skips steps: fill the ones in between (the short way round)
        int diff = (step - lastStep + n) % n; const int dir = diff <= n / 2 ? 1 : -1; if (dir < 0) diff = n - diff;
        for (int k = 1; k < diff; ++k) put ((lastStep + dir * k + n * 2) % n);
    }
    put (step); lastStep = step;
    if (sk::motion::on() && rnd() < 0.5f) burst (p, 2, 30.0f);
    repaint();
}

void BlinkstepMap::mouseDown (const juce::MouseEvent& e)
{
    const juce::Point<float> c (kCx, kCy);
    if (e.position.getDistanceFrom (c) > 1.65f * kR) return;
    if (view.mode == mGate && ! e.mods.isAltDown())
    {
        editKind = 2; lastStep = -1; lvl = view.stepLvl;
        if (juce::roundToInt (typed.getParam (pPattern)) != gDrawn)
        {
            // start from what you hear: the open steps now are full, the shut ones closed
            for (int i = 0; i < Dsp::kMaxSteps; ++i)
            {
                const bool on = i < view.steps ? ((view.mask >> i) & 1u) != 0 : true;
                lvl[(size_t) i] = on ? 100 : 0; typed.postEvent (Dsp::evStepLevel, (float) i, on ? 1.0f : 0.0f);
            }
            if (setParam) setParam (pPattern, (float) gDrawn);
        }
        roseEdit (e.position, e.mods.isPopupMenu());
    }
    else pathEdit (e, true);
}

void BlinkstepMap::mouseDrag (const juce::MouseEvent& e)
{
    if (editKind == 2) roseEdit (e.position, e.mods.isPopupMenu());
    else if (editKind == 1) pathEdit (e, false);
}

void BlinkstepMap::mouseUp (const juce::MouseEvent&) { editKind = 0; dragPt = -1; lastStep = -1; repaint(); }

void BlinkstepMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.position.getDistanceFrom ({ kCx, kCy }) > 1.65f * kR) return;
    if (view.mode == mGate && ! e.mods.isAltDown()) for (int i = 0; i < Dsp::kMaxSteps; ++i) typed.postEvent (Dsp::evStepLevel, (float) i, 1.0f);
    else typed.postEvent (Dsp::evPathCount, 0.0f);
    editKind = 0; repaint();
}

bool BlinkstepMap::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void BlinkstepMap::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); break; }
    repaint();
}

//==============================================================================
BlinkstepEditor::BlinkstepEditor (BlinkstepProcessor& p)
    : Editor (p, { "Blink", "step", "stutters your sound round the room",
                   "BLINKSTEP", "STUTTER AND GATE PANNER", { "BLINK" }, sk::ui::Emblem::portal, 3, "BOOK III", 3, 5 }),
      typed (p), map (p), sound (p, Dsp::kMaxSeconds),
      set (p, "Blinkstep", [this] (const sk::rite::TakeSet<BlinkstepProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<BlinkstepProcessor>::Out& out)
      {
          // the kept sound, at the plugin's rate
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const int srcLen = juce::jmin ((int) s.meta[2], (int) s.audio.size());
          const int len = juce::jmax (1, (int) (srcLen / ratio));
          if (len < 64) return false;
          std::vector<float> src ((size_t) len);
          sk::resampleSinc (s.audio.data(), srcLen, ratio, src.data(), len);
          std::vector<float> prm (s.params.begin(), s.params.begin() + kNumParams);
          std::vector<render::Take> takes;
          std::string drawn; { const juce::ScopedLock sl (drawnLock); drawn = drawnShared; }
          if (! render::renderTakes (prm, src, s.rate, s.seed, hostBpm.load(), takes, &cancel, drawn)) return false;
          for (auto& t : takes)
          {
              out.L.push_back (std::move (t.L));
              out.R.push_back (std::move (t.R));
              out.labels.push_back (juce::String (t.label));
          }
          return ! out.L.empty();
      })
{
    setMap (map);
    setTightRows();
    map.setParam = [this] (int p, float v) { setParamNow (p, v); };

    // ---- the plate (860 x 212)
    const int rowH = 24;
    auto list = [this] (int param, int cols, juce::Rectangle<int> r)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, param, cols);
        cg->setListStyle (true);
        cg->setTooltip (proc.paramHelp (param));
        return plate (std::move (cg), r);
    };
    auto plateRow = [this] (int param, const juce::String& label, juce::Rectangle<int> r)
    {
        auto row = std::make_unique<sk::ui::Row> (proc, param, label);
        row->setStacked (true);
        return plate (std::move (row), r);
    };

    plate (std::make_unique<Caption> ("TRIGGER"), { 16, 8, 96, 18 });
    list (pTrigger, 1, { 12, 28, 100, rowH * 5 });

    stutterPlate.push_back (plate (std::make_unique<Caption> ("COLOUR"), { 122, 8, 96, 18 }));
    stutterPlate.push_back (list (pColour, 1, { 118, 28, 100, rowH * 5 }));
    stutterPlate.push_back (plateRow (pColourAmt, "Amount", { 228, 28, 116, 27 }));
    stutterPlate.push_back (plateRow (pFade, "Fade", { 228, 58, 116, 27 }));
    stutterPlate.push_back (plateRow (pReverse, "Reverse", { 228, 88, 116, 27 }));
    everyRow   = plateRow (pEvery, "Every", { 228, 118, 116, 27 });
    everyMsRow = plateRow (pEveryMs, "Every (ms)", { 228, 118, 116, 27 });
    sensRow    = plateRow (pSens, "Sensitivity", { 228, 118, 116, 27 });
    stutterPlate.push_back (plateRow (pTail, "Tail", { 352, 28, 76, 27 }));

    gatePlate.push_back (plate (std::make_unique<Caption> ("PATTERN"), { 122, 8, 96, 18 }));
    gatePlate.push_back (list (pPattern, 1, { 118, 28, 100, rowH * 7 - 28 }));
    gatePlate.push_back (plate (std::make_unique<Caption> ("STEPS"), { 232, 8, 96, 18 }));
    gatePlate.push_back (list (pSteps, 1, { 228, 28, 100, rowH * 4 }));

    {
        auto b = std::make_unique<sk::ui::TextButton> ("STUTTER NOW");
        b->setTooltip ("Stutter what is coming in now (in Gate mode this goes back to Stutter first). With the Hand trigger this is the only way a stutter starts.");
        b->onClick = [this]
        {
            if (juce::roundToInt (typed.getParam (pMode)) != mStutter) setParamNow (pMode, (float) mStutter);
            typed.sendCommand (cmdStutter);
        };
        plate (std::move (b), { 12, 168, 100, 30 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("GATE");
        b->setTooltip (proc.paramHelp (pMode));
        b->onClick = [this] { setParamNow (pMode, juce::roundToInt (typed.getParam (pMode)) == mGate ? (float) mStutter : (float) mGate); };
        gateButton = plate (std::move (b), { 118, 168, 100, 30 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("HOLD");
        b->setTooltip (proc.paramHelp (pHold));
        b->onClick = [this] { setParamNow (pHold, typed.getParam (pHold) > 0.5f ? 0.0f : 1.0f); };
        holdButton = plate (std::move (b), { 228, 168, 116, 30 });
    }
    autoAmtRow = plateRow (pAutoAmt, "Push", { 352, 58, 76, 27 });
    autoVarRow = plateRow (pAutoVar, "Vary", { 352, 88, 76, 27 });
    {
        auto b = std::make_unique<sk::ui::TextButton> ("HANDS OFF");
        b->setTooltip (proc.paramHelp (pAuto));
        b->onClick = [this] { setParamNow (pAuto, typed.getParam (pAuto) > 0.5f ? 0.0f : 1.0f); };
        autoButton = plate (std::move (b), { 352, 124, 84, 30 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("SHAPES");
        b->setTooltip ("Start from a drawn shape: a gate pattern (heartbeat, swell, ramps ...) or a path round the room (figure 8, star, tunnel ...), or roll the dice. Then draw on the room to change it.");
        b->onClick = [this] { shapesMenu(); };
        plate (std::move (b), { 352, 168, 84, 30 });
    }

    stutterPlate.push_back (plate (std::make_unique<Caption> ("SLICE"), { 704, 8, 140, 18 }));
    stutterPlate.push_back (list (pSlice, 2, { 700, 28, 152, rowH * 5 }));
    gatePlate.push_back (plate (std::make_unique<Caption> ("RATE"), { 704, 8, 140, 18 }));
    gatePlate.push_back (list (pGateRate, 2, { 700, 28, 152, rowH * 4 }));

    chip.readyText = "DRAG THE TAKES";
    chip.busyText = "STEPPING...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return sound.hasSound() && set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag the game takes of your kept sound into your DAW or game project (card IV sets how many, how long, how loud and stereo or mono). "
                     "Press ARM INPUT and play the sound, or drop a file on the room. Right-click to save a copy.");
    chip.setBounds (700, 150, 152, 24);   // (a member, not owned by the plate: a child of the map like the plate's widgets)
    map.addAndMakeVisible (chip);
    {
        auto b = std::make_unique<sk::ui::TextButton> ("ARM INPUT");
        b->setTooltip ("Keep the next sound that plays through Blinkstep (up to 10 seconds) for the game takes. It is saved with the session.");
        b->onClick = [this] { typed.sendCommand (cmdArm); };
        armButton = plate (std::move (b), { 700, 178, 74, 24 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("LADDER");
        b->setTooltip (proc.paramHelp (pLadder));
        b->onClick = [this] { setParamNow (pLadder, typed.getParam (pLadder) > 0.5f ? 0.0f : 1.0f); };
        ladderButton = plate (std::move (b), { 778, 178, 74, 24 });
    }

    map.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (sound.load (f, err)) map.message = "Kept: " + f.getFileNameWithoutExtension();
        else map.message = err;
        map.messageTicks = 120;
    };

    // ---- the five cards
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto art = [this, pv] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, pv, which] (juce::Graphics& g, juce::Rectangle<float> box)
        {
            const Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
            if (which == 0) artStutter (g, box, pv, v);
            else if (which == 1) artPath (g, box, pv, v);
            else if (which == 2) artShape (g, box, pv, v);
            else if (which == 3) artTakes (g, box, pv, v);
            else artOutput (g, box, pv, v);
        });
    };

    wideCard (0, "I THE STUTTER", "slice, repeats and pitch", art (0));
    sliceMsRow   = row (0, pSliceMs, "Slice time");
    stutterRows.push_back (sliceMsRow);
    stutterRows.push_back (row (0, pRepeats, "Repeats"));
    stutterRows.push_back (row (0, pChance, "Chance"));
    stutterRows.push_back (row (0, pRoll, "Roll"));
    stutterRows.push_back (row (0, pPitch, "Pitch step"));
    pitchModeRow = row (0, pPitchMode, "Pitch mode");
    stutterRows.push_back (pitchModeRow);
    // the gate's rows, laid in the same places (only one set shows)
    gateRows.push_back (row (0, pDepth, "Depth"));
    gateRows.push_back (row (0, pAttack, "Attack"));
    gateRows.push_back (row (0, pRelease, "Release"));
    gateHzRow = row (0, pGateHz, "Rate (free)");
    gateRows.push_back (gateHzRow);
    gateRows.push_back (row (0, pGateChance, "Drop and add"));
    gateRows.push_back (row (0, pStepPan, "Pan per step"));
    for (size_t i = 0; i < gateRows.size() && i < stutterRows.size(); ++i) gateRows[i]->setBounds (stutterRows[i]->getBounds());

    wideCard (0, "II THE PATH", "where each repeat goes", art (1));
    row (0, pPath, "Path");
    row (0, pWidth, "Width");
    row (0, pGlide, "Glide");
    row (0, pApDepth, "Auto-pan");
    apRateRow = row (0, pApRate, "Auto-pan rate");
    row (0, pAir, "Air");

    wideCard (0, "III SHAPE", "build and follow", art (2));
    row (0, pBuild, "Build");
    buildTimeRow = row (0, pBuildTime, "Build time");
    buildCurveRow = row (0, pBuildCurve, "Build curve");
    buildEndRow = row (0, pBuildEnd, "Build end");
    row (0, pFollow, "Follow");
    followToRow = row (0, pFollowTo, "Follow moves");

    wideCard (0, "IV GAME TAKES", "your kept sound, exported", art (3));
    row (0, pIntensity, "Intensity");
    row (0, pLoopLen, "Loop length");
    row (0, pExport, "Export");
    row (0, pKeepLen, "Keep length");
    row (0, pLoudness, "Loudness");
    takesRow = row (0, pTakes, "Takes");

    wideCard (0, "V OUTPUT", "mix, level and edges", art (4));
    row (0, pMixMode, "Mix mode");
    dryRow = row (0, pDry, "Dry");
    row (0, pWet, "Wet");
    row (0, pOutput, "Output");
    row (0, pCeiling, "Ceiling");
    row (0, pEdge, "Edges");

    enableLightMode();   // the light mode key (SkLight.h)
    finish();
    tick();
}

BlinkstepEditor::~BlinkstepEditor()
{
    map.removeChildComponent (&chip);
}

// ready-made drawings for the room: levels per step (the gate) and places on the path
void BlinkstepEditor::shapesMenu()
{
    using Pt = std::pair<float, float>;
    struct Shape { const char* name; std::function<float (int, int, juce::Random&)> level; };
    static const Shape steps[] = {
        { "Heartbeat",   [] (int i, int, juce::Random&) { static const float h[8] = { 1.0f, 0.55f, 0.0f, 0.0f, 0.9f, 0.45f, 0.0f, 0.0f }; return h[i & 7]; } },
        { "Stumble",     [] (int i, int, juce::Random&) { static const float h[8] = { 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.7f, 0.0f, 0.4f }; return h[i & 7]; } },
        { "Swell",       [] (int i, int n, juce::Random&) { return 0.12f + 0.88f * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) n)); } },
        { "Ramp up",     [] (int i, int n, juce::Random&) { return (float) (i + 1) / (float) n; } },
        { "Ramp down",   [] (int i, int n, juce::Random&) { return 1.0f - (float) i / (float) n; } },
        { "Staircase",   [] (int i, int, juce::Random&) { return (float) (i % 4 + 1) / 4.0f; } },
        { "Zipper",      [] (int i, int, juce::Random&) { return (i & 1) ? 0.3f : 1.0f; } },
        { "Pulse and rest", [] (int i, int n, juce::Random&) { return (i < n / 2) ? (i & 1 ? 0.0f : 1.0f) : 0.0f; } },
        { "Dice",        [] (int, int, juce::Random& r) { return r.nextFloat() < 0.28f ? 0.0f : 0.25f + 0.75f * r.nextFloat(); } },
    };
    struct Path { const char* name; std::vector<Pt> pts; };
    auto ring = [] (int n, float d, float start = 0.0f) { std::vector<Pt> v; for (int i = 0; i < n; ++i) v.push_back ({ start + 360.0f * (float) i / (float) n - (start + 360.0f * (float) i / (float) n > 180.0f ? 360.0f : 0.0f), d }); return v; };
    static std::vector<Path> paths;
    paths = {
        { "Figure 8",   { { -60, 1.0f }, { -20, 0.45f }, { 20, 0.45f }, { 60, 1.0f }, { 150, 1.2f }, { 180, 1.4f }, { -150, 1.2f }, { -120, 1.1f } } },
        { "Star",       { { 0, 1.1f }, { 144, 1.1f }, { -72, 1.1f }, { 72, 1.1f }, { -144, 1.1f } } },
        { "Zigzag",     { { -85, 1.0f }, { -45, 0.5f }, { 0, 1.0f }, { 45, 0.5f }, { 85, 1.0f } } },
        { "Pendulum",   { { -90, 1.0f }, { 90, 1.0f }, { -70, 1.0f }, { 70, 1.0f }, { -45, 1.0f }, { 45, 1.0f }, { -20, 1.0f }, { 20, 1.0f } } },
        { "Tunnel",     { { 0, 0.25f }, { 0, 1.5f }, { 180, 1.5f }, { 180, 0.25f } } },
        { "Orbit in",   { { -150, 1.55f }, { -105, 1.35f }, { -60, 1.15f }, { -15, 0.95f }, { 30, 0.75f }, { 75, 0.55f }, { 120, 0.4f }, { 165, 0.3f } } },
        { "Square",     { { -45, 1.0f }, { 45, 1.0f }, { 135, 1.0f }, { -135, 1.0f } } },
        { "Round the room", { ring (8, 1.0f) } },
    };
    juce::PopupMenu m;
    m.addSectionHeader ("GATE STEPS");
    for (int i = 0; i < (int) std::size (steps); ++i) m.addItem (100 + i, steps[i].name);
    m.addSeparator();
    m.addSectionHeader ("PATH");
    for (int i = 0; i < (int) paths.size(); ++i) m.addItem (200 + i, paths[(size_t) i].name);
    m.addItem (299, "Wander (dice)");
    m.addSeparator();
    m.addItem (300, "Clear the drawing");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&map), [this] (int r)
    {
        if (r == 0) return;
        juce::Random rng ((juce::int64) juce::Time::getMillisecondCounter());
        if (r >= 100 && r < 200)
        {
            const int n = juce::jmax (1, map.currentView().steps);
            for (int i = 0; i < 32; ++i) typed.postEvent (Dsp::evStepLevel, (float) i, steps[r - 100].level (i % n, n, rng));
            setParamNow (pPattern, (float) gDrawn);
        }
        else if (r >= 200 && r < 300)
        {
            std::vector<Pt> pts;
            if (r == 299) for (int i = 0; i < 8; ++i) pts.push_back ({ rng.nextFloat() * 340.0f - 170.0f, 0.3f + 1.2f * rng.nextFloat() });
            else pts = paths[(size_t) (r - 200)].pts;
            for (int i = 0; i < (int) pts.size() && i < Dsp::kMaxPts; ++i) typed.postEvent (Dsp::evPathPoint, (float) i, pts[(size_t) i].first, pts[(size_t) i].second);
            typed.postEvent (Dsp::evPathCount, (float) juce::jmin ((int) pts.size(), Dsp::kMaxPts));
            setParamNow (pPath, (float) aDrawn);
        }
        else if (r == 300)
        {
            for (int i = 0; i < 32; ++i) typed.postEvent (Dsp::evStepLevel, (float) i, 1.0f);
            typed.postEvent (Dsp::evPathCount, 0.0f);
        }
    });
}

void BlinkstepEditor::setParamNow (int param, float value)
{
    if (auto* prm = typed.state->getParameter (typed.info (param).id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
        prm->endChangeGesture();
    }
}

void BlinkstepEditor::tick()
{
    if (map.hasView()) { const juce::ScopedLock sl (drawnLock); drawnShared = map.drawnText(); }
    const bool gate = juce::roundToInt (typed.getParam (pMode)) == mGate;
    const int trig = juce::roundToInt (typed.getParam (pTrigger));
    for (auto* c : stutterPlate) if (c != nullptr) c->setVisible (! gate);
    for (auto* c : gatePlate) if (c != nullptr) c->setVisible (gate);
    for (auto* r : stutterRows) if (r != nullptr) r->setVisible (! gate);
    for (auto* r : gateRows) if (r != nullptr) r->setVisible (gate);
    if (everyRow != nullptr) everyRow->setVisible (! gate && trig == tGrid);
    if (everyMsRow != nullptr) everyMsRow->setVisible (! gate && trig == tFree);
    if (sensRow != nullptr) sensRow->setVisible (! gate && trig == tHits);
    if (gateButton != nullptr) gateButton->setToggleState (gate, juce::dontSendNotification);
    if (autoAmtRow != nullptr) autoAmtRow->setDimmed (typed.getParam (pAuto) <= 0.5f, "Hands Off is off");
    if (autoVarRow != nullptr) autoVarRow->setDimmed (typed.getParam (pAuto) <= 0.5f, "Hands Off is off");
    if (autoButton != nullptr) autoButton->setToggleState (typed.getParam (pAuto) > 0.5f, juce::dontSendNotification);
    if (holdButton != nullptr) holdButton->setToggleState (typed.getParam (pHold) > 0.5f, juce::dontSendNotification);
    if (ladderButton != nullptr) ladderButton->setToggleState (typed.getParam (pLadder) > 0.5f, juce::dontSendNotification);

    // rows that count only with another setting
    if (sliceMsRow != nullptr) sliceMsRow->setDimmed (juce::roundToInt (typed.getParam (pSlice)) != 8, "Slice is a note length: pick Free on the plate");
    if (gateHzRow != nullptr) gateHzRow->setDimmed (juce::roundToInt (typed.getParam (pGateRate)) != 7, "Rate is a note length: pick Free on the plate");
    if (apRateRow != nullptr) apRateRow->setDimmed (typed.getParam (pApDepth) <= 0.0f, "Auto-pan is off");
    const bool build = typed.getParam (pBuild) > 0.0f;
    if (buildTimeRow != nullptr) buildTimeRow->setDimmed (! build, "Build is off");
    if (buildEndRow != nullptr) buildEndRow->setDimmed (! build, "Build is off");
    if (buildCurveRow != nullptr) buildCurveRow->setDimmed (! build, "Build is off");
    if (followToRow != nullptr) followToRow->setDimmed (typed.getParam (pFollow) <= 0.0f, "Follow is off");
    if (takesRow != nullptr) takesRow->setDimmed (typed.getParam (pLadder) > 0.5f, "The Intensity Ladder makes five takes");

    if (map.hasView())
    {
        const auto& v = map.currentView();
        hostBpm.store (v.bpm > 20.0f ? (double) v.bpm : 120.0);
        const bool changed = sound.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures) { sound.captured(); map.message = "Kept the sound from the input"; map.messageTicks = 120; }
        lastCaptures = v.captures;
        set.poll (changed, sound.hasSound());
        if (armButton != nullptr)
        {
            armButton->setToggleState (v.armed || v.recording, juce::dontSendNotification);
            armButton->setButtonText (v.recording ? "KEEPING" : (v.armed ? "ARMED..." : "ARM INPUT"));
        }
    }
    chip.repaint();
}

void BlinkstepEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    const auto& v = map.currentView();
    const bool gate = v.mode == mGate;
    if (gate) { labels.add ("STEP"); values.add (juce::String (v.step + 1) + " / " + juce::String (v.steps)); }
    else { labels.add ("STUTTERS"); values.add (juce::String (v.seq)); }
    labels.add ("SOUND");
    values.add (sound.hasSound() ? sound.soundName() + " (" + juce::String (sound.seconds(), 1) + " s)" : juce::String ("none kept"));
    rightLabel = gate ? "GATE" : "STUTTER";
    rightValue = gate ? fmt (pPattern) + ", " + fmt (pGateRate) : fmt (pSlice) + ", " + fmt (pPath);
}
