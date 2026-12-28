#pragma once

// Tactile touches for the kit's controls (every plugin built on it):
//   - a slider has ten detents: as you drag the thumb over one, its notch flashes and the thumb gives a small bump
//   - a dial held at its maximum gives off a few small runes that drift off the ring and fade (one every third of a second or so)
//   - a button has four small runes in its corners that wake one after another when the mouse is over it and flash when pressed
// Everything is drawn in the plugin's own colours, is faint on purpose, and stops when motion is off (sk::motion::on()).

#include <juce_gui_basics/juce_gui_basics.h>
#include "../SkMotion.h"
#include <cmath>
#include <vector>

namespace sk::tactile
{
    constexpr float kPi = juce::MathConstants<float>::pi;

    // twelve little runes, each a few strokes in a box about 8 wide and 10 high, centred on 0
    inline juce::Path runePath (int i, float s)
    {
        using P = juce::Point<float>;
        static const std::vector<std::vector<std::vector<P>>> R =
        {
            { { { 0, -5 }, { 0, 5 } }, { { 0, -5 }, { 4, -2 } }, { { 0, 0 }, { 4, -3 } } },
            { { { -3, -5 }, { -3, 5 } }, { { -3, -5 }, { 3, 0 }, { -3, 5 } } },
            { { { -3, -5 }, { 3, 5 } }, { { 3, -5 }, { -3, 5 } } },
            { { { 0, -5 }, { 0, 5 } }, { { -3, -2 }, { 3, 2 } } },
            { { { -3, 5 }, { 0, -5 }, { 3, 5 } }, { { -2, 1 }, { 2, 1 } } },
            { { { -3, -5 }, { -3, 5 } }, { { 3, -5 }, { 3, 5 } }, { { -3, 0 }, { 3, 0 } } },
            { { { 0, -5 }, { 4, 0 }, { 0, 5 }, { -4, 0 }, { 0, -5 } } },
            { { { -3, -5 }, { 3, -1 }, { -3, 3 } }, { { 0, 3 }, { 0, 6 } } },
            { { { -4, 5 }, { 0, -5 }, { 4, 5 } } },
            { { { 0, -5 }, { 0, 5 } }, { { -3, 2 }, { 0, -1 }, { 3, 2 } } },
            { { { -3, -5 }, { 3, 5 } }, { { -3, 5 }, { -3, -5 } } },
            { { { -4, -3 }, { 0, 5 }, { 4, -3 } }, { { 0, -5 }, { 0, 1 } } }
        };
        juce::Path p;
        for (const auto& line : R[(size_t) (i % 12)])
        {
            bool first = true;
            for (const auto& pt : line)
            {
                if (first) p.startNewSubPath (pt.x * s, pt.y * s); else p.lineTo (pt.x * s, pt.y * s);
                first = false;
            }
        }
        return p;
    }

    struct Rune { float a, t, life, rot; int glyph; };

    // The state of one slider or dial: its detent flashes and its runes. It lives on the control (as a property) and repaints it from a
    // 30 Hz timer only while something is moving.
    class State : public juce::ReferenceCountedObject, private juce::Timer
    {
    public:
        float flash[11] {};
        float bump = 0.0f;
        std::vector<Rune> runes;
        bool atMax = false;

        void attach (juce::Component& c) { owner = &c; }
        ~State() override { stopTimer(); }

        // a slider: call while drawing it. `dragging`: the mouse is down on it.
        void detents (float prop, bool dragging)
        {
            if (! sk::motion::on()) return;
            if (! dragging) { lastDet = -1; return; }
            const float x = prop * 10.0f;
            const int k = juce::jlimit (0, 10, juce::roundToInt (x));
            if (std::abs (x - (float) k) < 0.12f && k != lastDet) { lastDet = k; flash[k] = 1.0f; bump = 1.0f; run(); }
            else if (std::abs (x - (float) k) > 0.3f) lastDet = -1;
        }

        // a dial: call while drawing it with whether it is at its maximum now
        void maxed (bool nowMax)
        {
            if (! sk::motion::on()) { atMax = false; return; }
            if (nowMax && ! atMax) for (int i = 0; i < 4; ++i) addRune ((float) i * 0.5f);   // a few at once, so it reads at once
            atMax = nowMax;
            if (atMax || ! runes.empty()) run();
        }

    private:
        void run()
        {
            if (owner != nullptr && ! isTimerRunning()) { last = juce::Time::getMillisecondCounterHiRes(); startTimerHz (30); }
        }

        void addRune (float age)
        {
            runes.push_back ({ rnd.nextFloat(), age, 2.0f + 1.2f * rnd.nextFloat(), (rnd.nextFloat() - 0.5f) * 0.8f, rnd.nextInt (12) });
        }

        void timerCallback() override
        {
            if (owner == nullptr) { stopTimer(); return; }
            const double now = juce::Time::getMillisecondCounterHiRes();
            const float dt = (float) juce::jlimit (0.0, 0.06, (now - last) * 0.001);
            last = now;
            bool busy = false;
            for (auto& f : flash) { if (f > 0.01f) { f *= std::pow (0.002f, dt); busy = true; } else f = 0.0f; }
            if (bump > 0.01f) { bump *= std::pow (0.0005f, dt); busy = true; } else bump = 0.0f;
            if (atMax)
            {
                spawnIn -= dt;
                if (spawnIn <= 0.0f) { addRune (0.0f); spawnIn = 0.22f + 0.25f * rnd.nextFloat(); }
                busy = true;
            }
            for (auto& r : runes) r.t += dt;
            runes.erase (std::remove_if (runes.begin(), runes.end(), [] (const Rune& r) { return r.t >= r.life; }), runes.end());
            if (! runes.empty()) busy = true;
            owner->repaint();
            if (! busy) stopTimer();
        }

        juce::Component::SafePointer<juce::Component> owner;
        int lastDet = -1;
        float spawnIn = 0.3f;
        double last = 0.0;
        juce::Random rnd;
    };

    inline State& of (juce::Component& c)
    {
        auto& props = c.getProperties();
        if (auto* s = dynamic_cast<State*> (props["skTac"].getObject())) return *s;
        auto* s = new State();
        s->attach (c);
        props.set ("skTac", juce::var (s));
        return *s;
    }

    // ten notches above a track from x0 to x1 (the one the thumb just crossed flashes)
    inline void drawDetents (juce::Graphics& g, const State& st, float x0, float x1, float cy, juce::Colour dim, juce::Colour lit)
    {
        for (int k = 0; k <= 10; ++k)
        {
            const float x = x0 + (x1 - x0) * (float) k / 10.0f, f = st.flash[k];
            g.setColour (f > 0.02f ? lit.withAlpha (0.55f + 0.45f * f) : dim.withAlpha (0.42f));
            g.drawLine (x, cy - 7.5f - f * 3.0f, x, cy - 4.5f, 1.0f + f * 1.2f);
        }
    }

    // runes drifting off a dial at its maximum. Angles as the kit's dials use them: a point is (c.x + r sin a, c.y - r cos a).
    inline void drawRunes (juce::Graphics& g, const State& st, juce::Point<float> c, float r, float a0, float a1, float drift,
                           juce::Colour glow, juce::Colour bright, juce::Rectangle<float> box = {})   // box: a rune is gone before it reaches its edge (empty: no edge)
    {
        for (const auto& ru : st.runes)
        {
            const float u = ru.t / ru.life, rr = r + 3.0f + u * drift, a = a0 + ru.a * (a1 - a0);
            float al = 0.6f * std::sin (kPi * juce::jmin (1.0f, u * 1.15f)) * (1.0f - u * 0.4f);
            if (! box.isEmpty())
            {
                const float x = c.x + rr * std::sin (a), y = c.y - rr * std::cos (a);
                const float room = juce::jmin (juce::jmin (x - box.getX(), box.getRight() - x), juce::jmin (y - box.getY(), box.getBottom() - y));
                al *= juce::jlimit (0.0f, 1.0f, (room - 4.0f) / 3.0f);   // (4 px: the rune's own half height and its glow)
            }
            if (al < 0.02f) continue;
            auto p = runePath (ru.glyph, 0.7f - 0.15f * u);
            p.applyTransform (juce::AffineTransform::rotation (a + ru.rot * u * 0.7f).translated (c.x + rr * std::sin (a), c.y - rr * std::cos (a)));
            g.setColour (glow.withAlpha (al * 0.4f));
            g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (bright.withAlpha (al));
            g.strokePath (p, juce::PathStrokeType (1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // Four runes in the corners of a button: dim at rest, they wake one after another while the mouse is over it, flash when pressed
    // and stay lit while the button is on. (A member of the button; it repaints the button from a timer only while moving.)
    class CornerFx : private juce::Timer
    {
    public:
        explicit CornerFx (juce::Component& c) : owner (c) {}
        ~CornerFx() override { stopTimer(); }

        void set (bool over, bool down)
        {
            if (! sk::motion::on()) { hover = false; return; }
            if (down && ! wasDown) flashV = 1.0f;
            wasDown = down;
            hover = over;
            if (! isTimerRunning() && (hover || held > 0.0f || flashV > 0.0f)) { last = juce::Time::getMillisecondCounterHiRes(); startTimerHz (30); }
        }

        void paint (juce::Graphics& g, juce::Rectangle<float> b, juce::Colour dim, juce::Colour lit, bool isOn) const
        {
            if (b.getWidth() < 80.0f || b.getHeight() < 22.0f) return;   // too small for a rune clear of the text and the edge
            const float in = 12.0f;
            const juce::Point<float> pos[4] = { { b.getX() + in, b.getY() + in }, { b.getRight() - in, b.getY() + in },
                                                { b.getX() + in, b.getBottom() - in }, { b.getRight() - in, b.getBottom() - in } };
            for (int i = 0; i < 4; ++i)
            {
                const float k = isOn ? 1.0f : juce::jlimit (0.0f, 1.0f, (held - 0.05f * (float) i) / 0.15f);
                auto p = runePath (i, 0.55f);
                p.applyTransform (juce::AffineTransform::translation (pos[(size_t) i].x, pos[(size_t) i].y));
                if (k > 0.05f || flashV > 0.02f)
                {
                    g.setColour (lit.withAlpha (juce::jmin (1.0f, 0.18f * k + 0.5f * flashV)));
                    g.strokePath (p, juce::PathStrokeType (3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                }
                g.setColour ((k > 0.0f ? lit : dim).withAlpha (0.2f + 0.8f * k));
                g.strokePath (p, juce::PathStrokeType (1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        }

    private:
        void timerCallback() override
        {
            const double now = juce::Time::getMillisecondCounterHiRes();
            const float dt = (float) juce::jlimit (0.0, 0.06, (now - last) * 0.001);
            last = now;
            held = hover ? held + dt : juce::jmax (0.0f, held - dt * 2.0f);
            if (held > 0.5f) held = 0.5f;
            flashV = flashV > 0.01f ? flashV * std::pow (0.004f, dt) : 0.0f;
            owner.repaint();
            if (! hover && held <= 0.0f && flashV <= 0.0f) stopTimer();
        }

        juce::Component& owner;
        bool hover = false, wasDown = false;
        float held = 0.0f, flashV = 0.0f;
        double last = 0.0;
    };
}
