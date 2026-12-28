#pragma once

// Seven small animations for the kit's controls (one set of helpers; every drawing uses the plugin's own colours):
//   1 toggle snap   - a switch's knob springs across and a ring leaves it (Spring, Pulse)
//   3 value tick    - the number beside a slider or dial hops up and brightens when it changes (Pulse)
//   4 choice slide  - the mark of a choice slides to the new choice (Spring on the index)
//   6 tab turn      - a tab's underline grows from its middle, twice as fast as the others (Ramp)
//   7 preset flip   - dials and sliders glide slowly to a loaded preset (SkMotion.h, presetLoaded)
//   8 meter embers  - a level that runs hot throws sparks (Embers)
//   9 level breath  - the ambient motes rise faster with the sound (SkMotion.h, Ambient)
// All of it stops when motion is off (sk::motion::on()), and `sk::motion::intensity()` (1 = normal; Cataclysm 2.x set 2) scales the overshoot,
// the hop, the rings and the sparks. Timers run only while something moves.

#include <juce_gui_basics/juce_gui_basics.h>
#include "../SkMotion.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace sk::anim
{
    inline float k() { return sk::motion::intensity(); }

    // A number that springs to its target and overshoots a little (more at higher intensity). `speed` 1 = normal, 2 = twice as fast.
    class Spring : private juce::Timer
    {
    public:
        explicit Spring (juce::Component& c, float speed = 1.0f) : owner (c), spd (speed) {}
        ~Spring() override { stopTimer(); }

        float get() const { return x; }
        bool moving() const { return isTimerRunning(); }
        void snap (float v) { x = target = v; vel = 0.0f; primed = true; stopTimer(); }
        void to (float t)
        {
            if (! primed || ! sk::motion::on()) { snap (t); return; }
            if (t == target) return;
            target = t;
            if (! isTimerRunning()) { last = juce::Time::getMillisecondCounterHiRes(); startTimerHz (60); }
        }

    private:
        void timerCallback() override
        {
            const double now = juce::Time::getMillisecondCounterHiRes();
            float dt = (float) juce::jlimit (0.0, 0.05, (now - last) * 0.001);
            last = now;
            const float w = 24.0f * spd, z = 0.5f / std::sqrt (juce::jmax (1.0f, k()));   // underdamped: it overshoots, more with intensity
            for (int i = 0; i < 4; ++i)
            {
                const float h = dt * 0.25f;
                vel += (w * w * (target - x) - 2.0f * z * w * vel) * h;
                x += vel * h;
            }
            if (std::abs (target - x) < 0.002f && std::abs (vel) < 0.02f) snap (target);
            owner.repaint();
        }

        juce::Component& owner;
        float spd, x = 0.0f, vel = 0.0f, target = 0.0f;
        bool primed = false;
        double last = 0.0;
    };

    // 1 -> 0 over `seconds` after fire(): a ring, a hop, a flash.
    class Pulse : private juce::Timer
    {
    public:
        explicit Pulse (juce::Component& c, float seconds = 0.5f) : owner (c), dur (seconds) {}
        ~Pulse() override { stopTimer(); }
        float get() const { return v; }
        void fire()
        {
            if (! sk::motion::on()) return;
            v = 1.0f;
            if (! isTimerRunning()) { last = juce::Time::getMillisecondCounterHiRes(); startTimerHz (40); }
        }

    private:
        void timerCallback() override
        {
            const double now = juce::Time::getMillisecondCounterHiRes();
            v -= (float) juce::jlimit (0.0, 0.05, (now - last) * 0.001) / dur;
            last = now;
            if (v <= 0.0f) { v = 0.0f; stopTimer(); }
            owner.repaint();
        }
        juce::Component& owner;
        float dur, v = 0.0f;
        double last = 0.0;
    };

    // 0..1 following a target in a fixed time (smoothstep): a tab's underline.
    class Ramp : private juce::Timer
    {
    public:
        explicit Ramp (juce::Component& c, float seconds = 0.15f) : owner (c), dur (seconds) {}
        ~Ramp() override { stopTimer(); }
        float get() const { const float u = juce::jlimit (0.0f, 1.0f, v); return u * u * (3.0f - 2.0f * u); }
        void to (float t)
        {
            if (! primed || ! sk::motion::on()) { v = target = t; primed = true; stopTimer(); return; }
            if (t == target) return;
            target = t;
            if (! isTimerRunning()) { last = juce::Time::getMillisecondCounterHiRes(); startTimerHz (60); }
        }

    private:
        void timerCallback() override
        {
            const double now = juce::Time::getMillisecondCounterHiRes();
            const float step = (float) juce::jlimit (0.0, 0.05, (now - last) * 0.001) / dur;
            last = now;
            v = v < target ? juce::jmin (target, v + step) : juce::jmax (target, v - step);
            if (v == target) stopTimer();
            owner.repaint();
        }
        juce::Component& owner;
        float dur, v = 0.0f, target = 0.0f;
        bool primed = false;
        double last = 0.0;
    };

    // The hop and brightness of a number that just changed (3). Call tick() when the text changes; use offset() and colour() while drawing.
    struct ValueTick
    {
        explicit ValueTick (juce::Component& c) : pulse (c, 0.2f) {}
        void changed (const juce::String& text)
        {
            if (text != last) { if (! last.isEmpty()) pulse.fire(); last = text; }
        }
        float offset() const { return -3.0f * k() * pulse.get(); }
        juce::Colour colour (juce::Colour base, juce::Colour hi) const { return base.interpolatedWith (hi, juce::jlimit (0.0f, 1.0f, 0.6f * k() * pulse.get())); }
        Pulse pulse;
        juce::String last;
    };

    // 8: a level that runs hot throws sparks from its tip. Call feed() while painting with where the level ends and how hot it is (0..1;
    // sparks start above 0.9), then draw() last. `slot` (0..7) is one emitter, for a window with several meters. It emits from its own
    // timer and repaints the owner while sparks live.
    class Embers : private juce::Timer
    {
    public:
        explicit Embers (juce::Component& c) : owner (c) {}
        ~Embers() override { stopTimer(); }

        void feed (juce::Point<float> tip, float hot, float dirX = 0.0f, float dirY = -1.0f, int slot = 0)
        {
            if (! sk::motion::on()) { parts.clear(); return; }
            auto& e = em[(size_t) juce::jlimit (0, 7, slot)];
            e.at = tip; e.heat = hot > 0.9f ? juce::jlimit (0.0f, 1.0f, (hot - 0.9f) * 10.0f) : 0.0f; e.dx = dirX; e.dy = dirY;
            if (! isTimerRunning() && (e.heat > 0.0f || ! parts.empty())) { last = juce::Time::getMillisecondCounterHiRes(); startTimerHz (40); }
        }

        void draw (juce::Graphics& g, juce::Colour a, juce::Colour b) const
        {
            for (const auto& p : parts)
            {
                const float u = p.life / p.max, al = juce::jmin (1.0f, u * 1.6f);
                const auto c = p.hue ? a : b;
                g.setColour (c.withAlpha (al * 0.28f));   // a soft halo round each spark so it reads at a glance
                g.fillEllipse (p.x - p.size * 1.4f, p.y - p.size * 1.4f, p.size * 3.8f, p.size * 3.8f);
                g.setColour (c.withAlpha (al));
                g.fillEllipse (p.x - p.size * 0.5f, p.y - p.size * 0.5f, p.size, p.size);
            }
        }

    private:
        struct P { float x, y, vx, vy, life, max, size; bool hue; };
        struct E { juce::Point<float> at; float heat = 0.0f, carry = 0.0f, dx = 0.0f, dy = -1.0f; };

        void timerCallback() override
        {
            const double now = juce::Time::getMillisecondCounterHiRes();
            const float dt = (float) juce::jlimit (0.0, 0.05, (now - last) * 0.001);
            last = now;
            for (auto& e : em)
            {
                if (e.heat <= 0.0f) { e.carry = 0.0f; continue; }
                e.carry += dt * 30.0f * k() * e.heat;
                while (e.carry >= 1.0f && parts.size() < 200)
                {
                    e.carry -= 1.0f;
                    const float sp = 40.0f + rnd.nextFloat() * 60.0f, ml = 0.8f + rnd.nextFloat() * 0.8f;
                    parts.push_back ({ e.at.x, e.at.y, e.dx * sp + (rnd.nextFloat() - 0.5f) * 60.0f, e.dy * sp + (rnd.nextFloat() - 0.5f) * 60.0f,
                                       ml, ml, (rnd.nextFloat() < 0.35f ? 4.5f : 3.0f) * (0.75f + 0.25f * k()), rnd.nextBool() });
                }
                e.carry = juce::jmin (e.carry, 2.0f);
                e.heat = 0.0f;   // painting feeds it again while the level stays hot
            }
            for (auto& p : parts) { p.life -= dt; p.x += p.vx * dt; p.y += p.vy * dt; }
            parts.erase (std::remove_if (parts.begin(), parts.end(), [] (const P& p) { return p.life <= 0.0f; }), parts.end());
            owner.repaint();
            if (parts.empty()) stopTimer();
        }

        juce::Component& owner;
        std::vector<P> parts;
        std::array<E, 8> em;
        double last = 0.0;
        juce::Random rnd;
    };
}
