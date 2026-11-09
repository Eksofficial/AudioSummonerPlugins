#pragma once

// Motion for every plugin: knobs that glide, glow and flash, fine control, quiet ambient
// movement, and a short dip that hides clicks when a preset changes.
//
//   - Plain C++ at the top (Ease, Glow, Flash, PeakHold, Dip, Motes): no JUCE; tested by
//     Common/Source/SummonerKit/tests/motion_test.cpp (compile with -DSK_MOTION_CORE_ONLY).
//   - JUCE at the bottom: animate() for slider drawing, drawHalo(), SliderFeel (shift = fine),
//     typeValue() (click a value to type it), Ambient (drifting motes behind an editor),
//     decorateSliders() (feel for every slider under a component).
//   - Everything is quick (a glide is ~100 ms) and quiet. Right-click the logo or the credit
//     line in any editor for "Reduce motion" (saved for the user, all plugins).
//   - To switch it all off for a build, set kMaster to false. Nothing else changes.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

#ifndef SK_MOTION_CORE_ONLY
 #include <juce_gui_basics/juce_gui_basics.h>
#endif

namespace sk::motion
{
    inline constexpr bool kMaster = true;   // false: no motion anywhere (compile-time kill switch)

#ifndef SK_MOTION_CORE_ONLY
    inline juce::File settingsFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("AudioSummoner").getChildFile ("motion.txt");
    }
    inline bool loadReduced() { return settingsFile().loadFileAsString().contains ("reduce=1"); }
    inline void saveReduced (bool r)
    {
        const auto f = settingsFile();
        f.getParentDirectory().createDirectory();
        f.replaceWithText (r ? "reduce=1" : "reduce=0");
    }
#else
    inline bool loadReduced() { return false; }
    inline void saveReduced (bool) {}
#endif

    inline std::atomic<bool>& reducedFlag() { static std::atomic<bool> f { loadReduced() }; return f; }
    inline void setReduced (bool r) { reducedFlag().store (r); saveReduced (r); }
    // true: animate. false: the user asked for less motion (everything snaps, nothing drifts).
    inline bool on() { return kMaster && ! reducedFlag().load (std::memory_order_relaxed); }

    //==========================================================================
    // Frame-rate independent glide toward a target (tau = time constant in seconds).
    inline float approach (float cur, float target, float dt, float tau)
    {
        if (dt <= 0.0f) return cur;
        if (tau <= 0.0f) return target;
        return cur + (target - cur) * (1.0f - std::exp (-dt / tau));
    }

    struct Ease
    {
        float v = 0.0f;
        bool primed = false;
        // returns true while the value is still moving
        bool step (float target, float dt, float tau, float eps, bool animate = true)
        {
            if (! primed || ! animate) { v = target; primed = true; return false; }
            v = approach (v, target, dt, tau);
            if (std::fabs (target - v) <= eps) { v = target; return false; }
            return true;
        }
    };

    // 0..1 hover / activity glow: up in ~40 ms, down in ~250 ms
    struct Glow
    {
        float v = 0.0f;
        bool step (bool target, float dt, bool animate = true)
        {
            const float t = target ? 1.0f : 0.0f;
            if (! animate) { v = t; return false; }
            v = approach (v, t, dt, target ? 0.04f : 0.22f);
            if (std::fabs (t - v) < 0.004f) { v = t; return false; }
            return true;
        }
    };

    // 1 -> 0 over 0.4 s: a ring that says "this just moved by itself"
    struct Flash
    {
        float v = 0.0f;
        void fire() { v = 1.0f; }
        bool step (float dt)
        {
            if (v <= 0.0f) return false;
            v = std::max (0.0f, v - dt / 0.4f);
            return v > 0.0f;
        }
    };

    // Meter ballistics: instant attack, ~120 ms fall, and a held peak marker.
    struct PeakHold
    {
        float v = 0.0f, held = 0.0f, holdTime = 0.0f;
        float step (float x, float dt)
        {
            v = x > v ? x : approach (v, x, dt, 0.12f);
            if (x >= held) { held = x; holdTime = 0.7f; }
            else if ((holdTime -= dt) <= 0.0f) held = approach (held, x, dt, 0.25f);
            return v;
        }
    };

    // A short dip in the output that hides the click of a preset change (audio thread).
    // trigger() starts it; next() is the gain for each sample. ~4 ms down, 2 ms low, ~14 ms up.
    struct Dip
    {
        void prepare (double sr)
        {
            sr = std::max (8000.0, sr);
            dn = (float) (1.0 / (0.004 * sr));
            up = (float) (1.0 / (0.014 * sr));
            holdN = (int) (0.002 * sr);
            state = 0; g = 1.0f;
        }
        void trigger() { state = 1; }
        bool active() const { return state != 0; }
        float next()
        {
            switch (state)
            {
                case 0: return 1.0f;
                case 1: g -= dn; if (g <= 0.0f) { g = 0.0f; state = 2; h = holdN; } break;
                case 2: if (h > 0) --h; else state = 3; break;
                default: g += up; if (g >= 1.0f) { g = 1.0f; state = 0; } break;
            }
            return g * g * (3.0f - 2.0f * g);   // smoothstep
        }
    private:
        int state = 0, h = 0, holdN = 96;
        float g = 1.0f, dn = 0.005f, up = 0.0015f;
    };

    // Drifting motes (embers, dust): positions in 0..1, slow, a little faster with the sound.
    struct Motes
    {
        static constexpr int N = 28;
        struct M { float x, y, speed, phase, size, sway; };
        std::array<M, N> m {};
        uint32_t rng = 0x9e3779b9u;

        float rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng & 0xffffffu) / 16777216.0f; }
        void seed (uint32_t s)
        {
            rng = s != 0u ? s : 0x9e3779b9u;
            for (auto& a : m) respawn (a, true);
        }
        void respawn (M& a, bool anywhere)
        {
            a.x = rnd();
            a.y = anywhere ? rnd() : 1.04f;
            a.speed = 0.012f + 0.03f * rnd();   // fraction of the height per second
            a.phase = rnd() * 6.2831853f;
            a.size = 0.8f + 1.4f * rnd();
            a.sway = 0.006f + 0.012f * rnd();
        }
        void step (float dt, float energy)
        {
            const float boost = 1.0f + 2.2f * std::min (1.0f, std::max (0.0f, energy));
            for (auto& a : m)
            {
                a.y -= a.speed * boost * dt;
                a.phase += dt * (0.5f + 1.3f * a.speed * 20.0f);
                a.x += std::sin (a.phase) * a.sway * dt * 6.0f;
                if (a.y < -0.04f) respawn (a, false);
                if (a.x < -0.02f) a.x += 1.04f;
                if (a.x > 1.02f)  a.x -= 1.04f;
            }
        }
        // 0..~0.2: twinkles slowly, brighter with the sound; fades in and out at the top and bottom
        float alpha (const M& a, float energy) const
        {
            const float tw = 0.55f + 0.45f * std::sin (a.phase * 1.7f);
            const float edge = std::min (1.0f, std::min (std::max (0.0f, a.y) * 6.0f, std::max (0.0f, 1.0f - a.y) * 6.0f));
            return 0.14f * tw * edge * (0.7f + 0.9f * std::min (1.0f, std::max (0.0f, energy)));
        }
    };
}

//==============================================================================
#ifndef SK_MOTION_CORE_ONLY
namespace sk::motion
{
    // ---- sliders: a glide, a hover glow and a flash, kept on the slider itself ----
    struct SliderAnim : public juce::ReferenceCountedObject
    {
        Ease e; Glow hot; Flash flash;
        float lastProportion = 0.0f;
        double last = 0.0;
        bool seen = false;
    };

    inline SliderAnim& animOf (juce::Slider& s)
    {
        auto& props = s.getProperties();
        if (auto* o = dynamic_cast<SliderAnim*> (props["skAnim"].getObject())) return *o;
        auto* a = new SliderAnim();
        props.set ("skAnim", juce::var (a));
        return *a;
    }

    struct Pose { float v, hot, flash; };

    // Call from a LookAndFeel draw function with the number being drawn (a 0..1 position for a
    // rotary, pixels for a linear slider). Returns the number to draw instead, plus the glow and
    // flash amounts. While you drag, the drawing follows your hand exactly; the glide is for
    // presets, automation and double-click resets. Schedules its own repaints while moving.
    inline Pose animate (juce::Slider& s, float target, float eps)
    {
        auto& a = animOf (s);
        const bool anim = on();
        const double now = juce::Time::getMillisecondCounterHiRes();
        const float dt = a.seen ? (float) juce::jlimit (0.0, 0.05, (now - a.last) * 0.001) : 0.0f;
        a.last = now;
        const bool drag = s.isMouseButtonDown();
        const float prop = (float) s.valueToProportionOfLength (s.getValue());

        bool moving = false;
        if (drag) { a.e.v = target; a.e.primed = true; }
        else moving |= a.e.step (target, dt, 0.035f, eps, anim);
        if (a.seen && anim && ! drag && std::fabs (prop - a.lastProportion) > 0.004f) a.flash.fire();
        a.lastProportion = prop;
        moving |= a.hot.step (s.isMouseOverOrDragging(), dt, anim);
        moving |= anim && a.flash.step (dt);
        a.seen = true;

        if (moving)
        {
            juce::Component::SafePointer<juce::Component> sp (&s);
            juce::MessageManager::callAsync ([sp] { if (sp != nullptr) sp->repaint(); });
        }
        return { a.e.v, a.hot.v, a.flash.v };
    }

    // A soft glow behind a hot control and a ring that expands when it moved on its own.
    inline void drawHalo (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col, float hot, float flash)
    {
        if (! on()) return;
        if (hot > 0.01f)
        {
            const float R = r * 1.7f;
            g.setGradientFill (juce::ColourGradient (col.withAlpha (0.22f * hot), c.x, c.y, col.withAlpha (0.0f), c.x + R, c.y, true));
            g.fillEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f);
        }
        if (flash > 0.01f)
        {
            const float rr = r + 3.0f + (1.0f - flash) * 9.0f;
            g.setColour (col.withAlpha (0.55f * flash));
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 1.2f);
        }
    }

    // ---- shift-drag = fine control (a tenth of the movement), for any slider ----
    class SliderFeel : public juce::MouseListener, public juce::ReferenceCountedObject
    {
    public:
        explicit SliderFeel (juce::Slider& sl) : s (sl) {}

        static void attach (juce::Slider& sl)
        {
            auto& props = sl.getProperties();
            if (props.contains ("skFeel")) return;
            auto* f = new SliderFeel (sl);
            props.set ("skFeel", juce::var (f));
            sl.addMouseListener (f, false);
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (! e.mods.isLeftButtonDown()) return;
            prev = virt = s.valueToProportionOfLength (s.getValue());
        }

        // (runs after the slider's own drag handling: its value is where your hand is)
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! e.mods.isLeftButtonDown() || s.getMaximum() <= s.getMinimum()) return;
            const double own = s.valueToProportionOfLength (s.getValue());
            const double d = own - prev;
            prev = own;
            virt = std::clamp (virt + d * (e.mods.isShiftDown() ? 0.1 : 1.0), 0.0, 1.0);
            if (std::fabs (virt - own) > 1.0e-9)
                s.setValue (s.proportionOfLengthToValue (virt), juce::sendNotificationSync);
        }

    private:
        juce::Slider& s;
        double prev = 0.0, virt = 0.0;
    };

    // Click a value to type it. `parse` turns the typed text into a value (default: the first
    // number in it); `format` gives the text to start from (default: the value as it is).
    inline void typeValue (juce::Component& anchor, juce::Slider& sl, const juce::String& title,
                           std::function<juce::String (double)> format = {},
                           std::function<double (const juce::String&)> parse = {})
    {
        auto* w = new juce::AlertWindow (title, "Type a value, then Enter.", juce::MessageBoxIconType::NoIcon, &anchor);
        w->addTextEditor ("v", format ? format (sl.getValue()) : juce::String (sl.getValue()));
        w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<juce::Slider> sp (&sl);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([w, sp, parse] (int r)
        {
            if (r == 1 && sp != nullptr)
            {
                const auto t = w->getTextEditorContents ("v");
                const double v = parse ? parse (t) : t.retainCharacters ("0123456789.-+").getDoubleValue();
                sp->setValue (v, juce::sendNotificationSync);
            }
        }), true);
        if (auto* te = w->getTextEditor ("v")) { te->selectAll(); te->grabKeyboardFocus(); }
    }

    // Shift = fine, for every slider under `root` (call once, after the editor has built its sliders).
    inline void decorateSliders (juce::Component& root)
    {
        if (auto* sl = dynamic_cast<juce::Slider*> (&root)) SliderFeel::attach (*sl);
        for (auto* c : root.getChildren()) decorateSliders (*c);
    }

    // ---- drifting motes behind an editor, a breathing glow, a little more alive with the sound ----
    class Ambient : public juce::Component, private juce::Timer
    {
    public:
        // colour: what the motes are drawn in; energy: the output level (0..1), may be empty
        Ambient (std::function<juce::Colour()> colour, std::function<float()> energy = {}, int count = 22)
            : colourFn (std::move (colour)), energyFn (std::move (energy)), n (std::min (count, Motes::N))
        {
            setInterceptsMouseClicks (false, false);
            motes.seed (0x5eed1234u);
            startTimerHz (24);
        }
        ~Ambient() override { stopTimer(); }

        // a soft breathing light at a point (the plugin's emblem)
        void setGlow (juce::Point<float> c, float radius) { glowC = c; glowR = radius; hasGlow = true; }

        void paint (juce::Graphics& g) override
        {
            if (! on()) return;
            const auto col = colourFn ? colourFn() : juce::Colours::white;
            const auto b = getLocalBounds().toFloat();
            if (hasGlow)
            {
                const float br = 0.5f + 0.5f * std::sin (t * 0.9f);
                const float a = 0.05f + 0.07f * br + 0.10f * energy;
                g.setGradientFill (juce::ColourGradient (col.withAlpha (a), glowC.x, glowC.y, col.withAlpha (0.0f), glowC.x + glowR, glowC.y, true));
                g.fillEllipse (glowC.x - glowR, glowC.y - glowR, glowR * 2.0f, glowR * 2.0f);
            }
            for (int i = 0; i < n; ++i)
            {
                const auto& a = motes.m[(size_t) i];
                const float al = motes.alpha (a, energy);
                if (al < 0.01f) continue;
                g.setColour (col.withAlpha (al));
                g.fillEllipse (a.x * b.getWidth() - a.size * 0.5f, a.y * b.getHeight() - a.size * 0.5f, a.size, a.size);
            }
        }

    private:
        void timerCallback() override
        {
            const bool anim = on();
            if (! anim)
            {
                if (wasOn) { repaint(); wasOn = false; }
                return;
            }
            wasOn = true;
            if (! isShowing()) return;
            constexpr float dt = 1.0f / 24.0f;
            t += dt;
            const float e = energyFn ? juce::jlimit (0.0f, 1.0f, energyFn()) : 0.0f;
            energy = e > energy ? e : approach (energy, e, dt, 0.35f);
            const auto b = getLocalBounds().toFloat();
            for (int i = 0; i < n; ++i)
            {
                const auto& a = motes.m[(size_t) i];
                repaint (juce::Rectangle<float> (a.x * b.getWidth() - 4.0f, a.y * b.getHeight() - 4.0f, 8.0f, 8.0f).getSmallestIntegerContainer());
            }
            motes.step (dt, energy);
            for (int i = 0; i < n; ++i)
            {
                const auto& a = motes.m[(size_t) i];
                repaint (juce::Rectangle<float> (a.x * b.getWidth() - 4.0f, a.y * b.getHeight() - 4.0f, 8.0f, 8.0f).getSmallestIntegerContainer());
            }
            if (hasGlow && (++glowTick & 3) == 0)
                repaint (juce::Rectangle<float> (glowC.x - glowR, glowC.y - glowR, glowR * 2.0f, glowR * 2.0f).getSmallestIntegerContainer());
        }

        std::function<juce::Colour()> colourFn;
        std::function<float()> energyFn;
        Motes motes;
        int n;
        float t = 0.0f, energy = 0.0f;
        juce::Point<float> glowC;
        float glowR = 0.0f;
        bool hasGlow = false, wasOn = true;
        int glowTick = 0;
    };

    // One call at the end of an editor's constructor: the ambient layer goes behind everything
    // (resize it in resized() too) and every slider gets shift = fine.
    inline void finishEditor (juce::Component& editor, Ambient& ambient)
    {
        editor.addAndMakeVisible (ambient);
        ambient.setBounds (editor.getLocalBounds());
        ambient.toBack();
        decorateSliders (editor);
    }
}
#endif
