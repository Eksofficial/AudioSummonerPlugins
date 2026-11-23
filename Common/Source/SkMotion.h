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
#include <chrono>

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

    // How strong this plugin's animations are (1 = normal). Every plugin is its own binary, so a window sets its own:
    // Cataclysm calls setIntensity (2.0f) and gets twice the overshoot, glow, sparks and breath (SkAnim.h).
    inline std::atomic<float>& intensityRef() { static std::atomic<float> f { 1.0f }; return f; }
    inline float intensity() { return intensityRef().load (std::memory_order_relaxed); }
    inline void setIntensity (float v) { intensityRef().store (std::max (0.25f, std::min (4.0f, v))); }

    // A preset has just been loaded (SkProcessor::applyPreset): for the next 0.8 s the dials and sliders glide slowly to their new places
    inline std::atomic<int64_t>& presetClock()
    {
        static std::atomic<int64_t> t { -100000 };
        return t;
    }
    inline int64_t nowMs() { return (int64_t) std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::steady_clock::now().time_since_epoch()).count(); }
    inline void presetLoaded() { presetClock().store (nowMs()); }
    inline bool presetRecent() { return nowMs() - presetClock().load() < 800; }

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

    // The animated graphics behind an editor. Each plugin picks a style that suits its design.
    enum class Style { dust, embers, ash, rain, wisps, stars, bubbles, leaves, sparks, orbit, ripples };

    // Drifting things in a 0..1 box, one behaviour per Style; a little livelier with the sound.
    struct Motes
    {
        static constexpr int N = 28;
        struct M { float x, y, speed, phase, size, sway, vx, vy, life, r; };
        std::array<M, N> m {};
        Style style = Style::dust;
        uint32_t rng = 0x9e3779b9u;

        float rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng & 0xffffffu) / 16777216.0f; }
        float rnd (float a, float b) { return a + (b - a) * rnd(); }

        void seed (uint32_t s, Style st)
        {
            style = st;
            rng = s != 0u ? s : 0x9e3779b9u;
            for (auto& a : m) respawn (a, true);
        }
        void seed (uint32_t s) { seed (s, style); }

        // room to leave around a mote when repainting it (in pixels)
        static float pad (Style st)
        {
            switch (st) { case Style::rain: return 20.0f; case Style::wisps: return 34.0f; case Style::ripples: return 50.0f;
                          case Style::bubbles: return 12.0f; case Style::sparks: return 14.0f; default: return 8.0f; }
        }

        void respawn (M& a, bool anywhere)
        {
            a.x = rnd(); a.y = anywhere ? rnd() : 1.04f;
            a.phase = rnd (0.0f, 6.2831853f); a.life = anywhere ? rnd() : 0.0f;
            a.vx = a.vy = 0.0f; a.r = 0.0f;
            switch (style)
            {
                case Style::dust:    a.speed = rnd (0.012f, 0.042f); a.size = rnd (0.8f, 2.2f); a.sway = rnd (0.006f, 0.018f); break;
                case Style::embers:  a.speed = rnd (0.04f, 0.11f);   a.size = rnd (1.0f, 2.6f); a.sway = rnd (0.01f, 0.03f); break;
                case Style::ash:     a.speed = rnd (0.015f, 0.04f);  a.size = rnd (0.9f, 2.0f); a.sway = rnd (0.02f, 0.05f);
                                     a.y = anywhere ? rnd() : -0.04f; break;
                case Style::rain:    a.speed = rnd (0.55f, 0.95f);   a.size = rnd (0.6f, 1.2f); a.sway = 0.0f; a.vx = -0.10f;
                                     a.y = anywhere ? rnd() : -0.08f; a.x = rnd (0.0f, 1.15f); break;
                case Style::wisps:   a.speed = rnd (0.008f, 0.022f); a.size = rnd (14.0f, 30.0f); a.sway = rnd (0.02f, 0.05f); break;
                case Style::stars:   a.speed = 0.0f; a.y = rnd(); a.size = rnd (1.0f, 2.8f); a.sway = rnd (0.002f, 0.006f); break;
                case Style::bubbles: a.speed = rnd (0.03f, 0.08f);   a.size = rnd (3.0f, 9.0f); a.sway = rnd (0.012f, 0.03f); break;
                case Style::leaves:  a.speed = rnd (0.02f, 0.05f);   a.size = rnd (3.0f, 5.5f); a.sway = rnd (0.03f, 0.07f);
                                     a.y = anywhere ? rnd() : -0.04f; break;
                case Style::sparks:  a.life = anywhere ? rnd() : 0.0f; a.speed = rnd (0.7f, 1.8f);   // lifetime in 1/s
                                     a.y = rnd (0.25f, 1.0f); a.vx = rnd (-0.25f, 0.45f); a.vy = rnd (-0.55f, -0.12f);
                                     a.size = rnd (0.9f, 1.8f); a.sway = 0.0f; break;
                case Style::orbit:   a.r = rnd (0.12f, 0.62f); a.speed = rnd (0.05f, 0.16f) * (rnd() < 0.5f ? -1.0f : 1.0f);
                                     a.size = rnd (1.0f, 2.4f); a.sway = 0.0f; a.y = 0.5f; break;
                case Style::ripples: a.life = rnd(); a.speed = rnd (0.18f, 0.35f); a.size = rnd (22.0f, 46.0f); a.sway = 0.0f; a.y = rnd(); break;
            }
        }

        void step (float dt, float energy, float tempo = 1.0f, float breath = 2.2f)
        {
            dt *= tempo;
            const float e = std::min (1.0f, std::max (0.0f, energy));
            const float boost = 1.0f + breath * e;   // (breath: how much the sound speeds the motes up)
            for (auto& a : m)
            {
                a.phase += dt * (0.5f + 1.3f * a.speed * 20.0f * (style == Style::embers ? 0.7f : 1.0f));
                switch (style)
                {
                    case Style::dust: case Style::embers: case Style::wisps: case Style::bubbles:
                        a.y -= a.speed * boost * dt;
                        a.x += std::sin (a.phase) * a.sway * dt * 6.0f;
                        if (a.y < -0.06f) respawn (a, false);
                        break;
                    case Style::ash: case Style::leaves:
                        a.y += a.speed * boost * dt;
                        a.x += std::sin (a.phase * 0.7f) * a.sway * dt * 6.0f;
                        if (a.y > 1.06f) respawn (a, false);
                        break;
                    case Style::rain:
                        a.y += a.speed * (0.8f + 0.6f * e) * dt;
                        a.x += a.vx * dt;
                        if (a.y > 1.08f) respawn (a, false);
                        break;
                    case Style::stars:
                        a.x += a.sway * dt * (0.5f + e);
                        break;
                    case Style::sparks:
                        a.life += a.speed * dt * (0.8f + 0.8f * e);
                        a.x += a.vx * dt * boost; a.y += a.vy * dt * boost;
                        if (a.life >= 1.0f) respawn (a, true), a.life = 0.0f;
                        break;
                    case Style::orbit:
                        a.phase += a.speed * dt * boost * 6.2831853f;
                        a.x = 0.5f + a.r * std::cos (a.phase);
                        a.y = 0.5f + a.r * 0.62f * std::sin (a.phase);
                        break;
                    case Style::ripples:
                        a.life += a.speed * dt * (0.7f + 0.9f * e);
                        if (a.life >= 1.0f) { a.life = 0.0f; a.x = rnd(); a.y = rnd(); }
                        break;
                }
                if (a.x < -0.04f) a.x += 1.08f;
                if (a.x > 1.04f)  a.x -= 1.08f;
            }
        }

        // 0..~0.25: how visible a mote is right now (twinkle, fade at the edges, brighter with the sound)
        float alpha (const M& a, float energy) const { return std::max (0.0f, rawAlpha (a, energy)); }
        float rawAlpha (const M& a, float energy) const
        {
            const float e = std::min (1.0f, std::max (0.0f, energy));
            const float edge = std::min (1.0f, std::min (std::max (0.0f, a.y) * 6.0f, std::max (0.0f, 1.0f - a.y) * 6.0f));
            const float lift = 0.7f + 0.9f * e;
            switch (style)
            {
                case Style::embers:  return 0.20f * (0.45f + 0.55f * std::sin (a.phase * 2.6f)) * edge * lift;
                case Style::stars:   return 0.22f * (0.30f + 0.70f * std::pow (0.5f + 0.5f * std::sin (a.phase * 1.4f), 2.0f)) * lift;
                case Style::ash:     return 0.11f * edge * lift;
                case Style::rain:    return 0.12f * lift;
                case Style::wisps:   return 0.085f * (0.6f + 0.4f * std::sin (a.phase * 0.8f)) * edge * lift;
                case Style::bubbles: return 0.16f * edge * lift;
                case Style::leaves:  return 0.15f * edge * lift;
                case Style::sparks:  return 0.30f * (1.0f - a.life) * (a.life < 0.08f ? a.life / 0.08f : 1.0f) * lift;
                case Style::orbit:   return 0.16f * (0.6f + 0.4f * std::sin (a.phase * 3.0f)) * lift;
                case Style::ripples: return 0.20f * (1.0f - a.life) * (1.0f - a.life) * lift;
                default: { const float tw = 0.55f + 0.45f * std::sin (a.phase * 1.7f); return 0.14f * tw * edge * lift; }
            }
        }
    };
}

//==============================================================================
#ifndef SK_MOTION_CORE_ONLY
namespace sk::motion
{
    // ---- sliders: a glide, a hover glow and a flash, kept on the slider itself ----
    // The glide / glow / flash for anything with a 0..1 position: sliders (via animate) or a plugin's own controls.
    struct Tween
    {
        Ease e; Glow hot; Flash flash;
        float lastProportion = 0.0f;
        double last = 0.0;
        bool seen = false;

        // target: the number being drawn; prop: the control's 0..1 value (to notice it moving by itself)
        struct Pose { float v, hot, flash; };
        Pose update (juce::Component& c, float target, float prop, bool hovering, bool dragging, float eps)
        {
            const bool anim = on();
            const double now = juce::Time::getMillisecondCounterHiRes();
            const float dt = seen ? (float) juce::jlimit (0.0, 0.05, (now - last) * 0.001) : 0.0f;
            last = now;
            bool moving = false;
            if (dragging) { e.v = target; e.primed = true; }
            else moving |= e.step (target, dt, presetRecent() ? 0.11f : 0.035f, eps, anim);   // a preset flip is a slow glide
            if (seen && anim && ! dragging && std::fabs (prop - lastProportion) > 0.004f) flash.fire();
            lastProportion = prop;
            moving |= hot.step (hovering, dt, anim);
            moving |= anim && flash.step (dt);
            seen = true;
            if (moving)
            {
                juce::Component::SafePointer<juce::Component> sp (&c);
                juce::MessageManager::callAsync ([sp] { if (sp != nullptr) sp->repaint(); });
            }
            return { e.v, hot.v, flash.v };
        }
    };

    struct SliderAnim : public juce::ReferenceCountedObject, public Tween {};

    inline SliderAnim& animOf (juce::Slider& s)
    {
        auto& props = s.getProperties();
        if (auto* o = dynamic_cast<SliderAnim*> (props["skAnim"].getObject())) return *o;
        auto* a = new SliderAnim();
        props.set ("skAnim", juce::var (a));
        return *a;
    }

    using Pose = Tween::Pose;

    // Call from a LookAndFeel draw function with the number being drawn (a 0..1 position for a
    // rotary, pixels for a linear slider). Returns the number to draw instead, plus the glow and
    // flash amounts. While you drag, the drawing follows your hand exactly; the glide is for
    // presets, automation and double-click resets. Schedules its own repaints while moving.
    inline Pose animate (juce::Slider& s, float target, float eps)
    {
        return animOf (s).update (s, target, (float) s.valueToProportionOfLength (s.getValue()),
                                  s.isMouseOverOrDragging(), s.isMouseButtonDown(), eps);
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

    // ---- the look of each plugin: which graphics drift behind it ----
    struct Look
    {
        Style style = Style::dust;
        int count = 18;        // how many (max Motes::N)
        float tempo = 1.0f;    // speed
        float tint = 0.0f;     // 0 = the plugin's accent, 1 = its text colour (cooler, paler)
        bool lightning = false;
    };

    inline Look lookFor (const juce::String& name)
    {
        const auto is = [&] (const char* n) { return name.containsIgnoreCase (n); };
        if (is ("Beastiary"))     return { Style::embers,  14, 0.7f, 0.0f, false };    // a camp fire's last sparks
        if (is ("Siegecraft"))    return { Style::sparks,  16, 1.0f, 0.2f, false };    // steel on steel
        if (is ("Haunt"))         return { Style::wisps,    7, 0.8f, 0.5f, false };    // slow ghost-light
        if (is ("Incant"))        return { Style::stars,   24, 0.7f, 0.0f, false };    // glints round a rune
        if (is ("Hearth"))        return { Style::embers,  22, 1.0f, 0.0f, false };    // a fire place
        if (is ("Weathercaller")) return { Style::rain,    26, 1.0f, 0.55f, true };    // rain, now and then lightning
        if (is ("Gauntlet"))      return { Style::orbit,   16, 1.0f, 0.0f, false };    // dice of fate in orbit
        if (is ("Castbound"))     return { Style::stars,   18, 1.3f, 0.2f, false };    // a comet's stars
        if (is ("Leviathan"))     return { Style::bubbles, 14, 1.0f, 0.5f, false };    // the deep
        if (is ("Loot"))          return { Style::stars,   20, 1.0f, 0.0f, false };    // glints on gold
        if (is ("Lich"))          return { Style::orbit,   14, 0.6f, 0.45f, false };   // souls circling
        if (is ("Portal"))        return { Style::orbit,   22, 1.5f, 0.1f, false };    // a swirl
        if (is ("Inferno"))       return { Style::embers,  26, 1.4f, 0.0f, false };    // rising fire
        if (is ("Legion"))        return { Style::dust,    18, 1.4f, 0.1f, false };    // dust of an army
        if (is ("Liturgy"))       return { Style::wisps,    6, 0.6f, 0.2f, false };    // incense
        if (is ("Harbinger"))     return { Style::ash,     16, 1.2f, 0.35f, false };   // cold ash
        if (is ("Hollow"))        return { Style::ripples,  5, 1.0f, 0.2f, false };    // echoes in an empty room
        if (is ("Masonry"))       return { Style::dust,    16, 0.7f, 0.1f, false };    // stone dust
        if (is ("Pan71"))         return { Style::orbit,   14, 1.0f, 0.0f, false };    // sources around you
        if (is ("Upmix"))         return { Style::stars,   20, 0.9f, 0.1f, false };
        if (is ("Matterize"))     return { Style::sparks,  14, 0.8f, 0.0f, false };    // polish
        if (is ("Loudmark"))      return { Style::ash,     14, 0.7f, 0.5f, false };
        if (is ("Downmix"))       return { Style::wisps,    6, 0.8f, 0.4f, false };
        if (is ("QuickSolo"))     return { Style::sparks,  10, 0.8f, 0.0f, false };
        if (is ("Conjure"))       return { Style::sparks,  12, 1.2f, 0.25f, false };   // conjured glints rising
        return {};
    }

    // The look of the plugin being built (set by the editor frame; read by its map).
    inline Look& currentLook() { static Look l; return l; }

    // Draw a field of motes into `b`. Each style has its own shape.
    inline void drawMotes (juce::Graphics& g, const Motes& mo, int n, juce::Rectangle<float> b, juce::Colour col, float energy)
    {
        for (int i = 0; i < std::min (n, Motes::N); ++i)
        {
            const auto& a = mo.m[(size_t) i];
            const float al = mo.alpha (a, energy);
            if (al < 0.008f) continue;
            const float px = b.getX() + a.x * b.getWidth(), py = b.getY() + a.y * b.getHeight();
            g.setColour (col.withAlpha (al));
            switch (mo.style)
            {
                case Style::embers:
                    g.fillEllipse (px - a.size * 0.5f, py - a.size * 0.5f, a.size, a.size);
                    g.setColour (col.withAlpha (al * 0.25f));
                    g.fillEllipse (px - a.size * 1.4f, py - a.size * 1.4f, a.size * 2.8f, a.size * 2.8f);
                    break;
                case Style::stars:
                    g.fillEllipse (px - a.size * 0.5f, py - a.size * 0.5f, a.size, a.size);
                    if (a.size > 1.8f && al > 0.1f)
                    {
                        const float L = a.size * 2.4f * (al * 5.0f);
                        g.drawLine (px - L, py, px + L, py, 0.8f);
                        g.drawLine (px, py - L, px, py + L, 0.8f);
                    }
                    break;
                case Style::rain:
                {
                    const float len = 9.0f + 10.0f * a.size;
                    g.drawLine (px, py, px + a.vx * len * 3.0f, py - len, 0.9f);
                    break;
                }
                case Style::wisps:
                    g.setGradientFill (juce::ColourGradient (col.withAlpha (al), px, py, col.withAlpha (0.0f), px + a.size, py, true));
                    g.fillEllipse (px - a.size, py - a.size * 1.3f, a.size * 2.0f, a.size * 2.6f);
                    break;
                case Style::bubbles:
                    g.drawEllipse (px - a.size * 0.5f, py - a.size * 0.5f, a.size, a.size, 0.9f);
                    g.fillEllipse (px - a.size * 0.2f, py - a.size * 0.3f, 1.4f, 1.4f);
                    break;
                case Style::leaves:
                {
                    juce::Path leaf;
                    leaf.addEllipse (-a.size, -a.size * 0.45f, a.size * 2.0f, a.size * 0.9f);
                    g.fillPath (leaf, juce::AffineTransform::rotation (a.phase * 1.3f).translated (px, py));
                    break;
                }
                case Style::sparks:
                {
                    const float len = 3.0f + 7.0f * (1.0f - a.life);
                    const float vl = std::sqrt (a.vx * a.vx + a.vy * a.vy) + 1.0e-4f;
                    g.drawLine (px, py, px - a.vx / vl * len, py - a.vy / vl * len, a.size);
                    break;
                }
                case Style::ripples:
                {
                    const float r = a.life * a.size;
                    g.drawEllipse (px - r, py - r * 0.6f, r * 2.0f, r * 1.2f, 0.9f);
                    break;
                }
                default:   // dust, ash, orbit
                    g.fillEllipse (px - a.size * 0.5f, py - a.size * 0.5f, a.size, a.size);
                    break;
            }
        }
    }

    // ---- animated graphics behind an editor, a breathing glow, a little more alive with the sound ----
    class Ambient : public juce::Component, private juce::Timer
    {
    public:
        // colour: the plugin's accent; text: its text colour (the cool end of the tint); energy: output level 0..1
        Ambient (std::function<juce::Colour()> colour, std::function<float()> energy = {}, std::function<juce::Colour()> text = {})
            : colourFn (std::move (colour)), textFn (std::move (text)), energyFn (std::move (energy))
        {
            setInterceptsMouseClicks (false, false);
            setLook (Look {});
            startTimerHz (24);
        }
        ~Ambient() override { stopTimer(); }

        void setLook (const Look& l)
        {
            look = l;
            n = std::min (l.count, Motes::N);
            motes.seed (0x5eed1234u, l.style);
        }

        // a soft breathing light at a point (the plugin's emblem)
        void setGlow (juce::Point<float> c, float radius) { glowC = c; glowR = radius; hasGlow = true; }

        void paint (juce::Graphics& g) override
        {
            if (! on()) return;
            auto col = colourFn ? colourFn() : juce::Colours::white;
            if (look.tint > 0.0f && textFn) col = col.interpolatedWith (textFn(), look.tint);
            const auto b = getLocalBounds().toFloat();
            if (flash > 0.0f)
            {
                g.setColour (col.withAlpha (0.07f * flash * flash));
                g.fillRect (b);
            }
            if (hasGlow)
            {
                const float br = 0.5f + 0.5f * std::sin (t * 0.9f);
                const float a = 0.05f + 0.07f * br + 0.18f * intensity() * energy + 0.25f * flash;
                g.setGradientFill (juce::ColourGradient (col.withAlpha (a), glowC.x, glowC.y, col.withAlpha (0.0f), glowC.x + glowR, glowC.y, true));
                g.fillEllipse (glowC.x - glowR, glowC.y - glowR, glowR * 2.0f, glowR * 2.0f);
            }
            drawMotes (g, motes, n, b, col, energy);
        }

    private:
        void dirty (const juce::Rectangle<float>& b)
        {
            const float pad = Motes::pad (look.style);
            for (int i = 0; i < n; ++i)
            {
                const auto& a = motes.m[(size_t) i];
                repaint (juce::Rectangle<float> (a.x * b.getWidth() - pad, a.y * b.getHeight() - pad, pad * 2.0f, pad * 2.0f).getSmallestIntegerContainer());
            }
        }

        void timerCallback() override
        {
            if (! on())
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
            dirty (b);
            motes.step (dt, energy, look.tempo, 4.5f * intensity());   // the level breath: the motes rise with the sound
            dirty (b);
            if (look.lightning)
            {
                // now and then a faint flash across the whole frame (and a stronger glow at the seal)
                nextFlash -= dt;
                if (nextFlash <= 0.0f && flash <= 0.0f) { flash = 1.0f; nextFlash = motes.rnd (5.0f, 13.0f); }
                if (flash > 0.0f) { flash = std::max (0.0f, flash - dt / 0.4f); repaint(); }
            }
            if (hasGlow && (++glowTick & 3) == 0)
                repaint (juce::Rectangle<float> (glowC.x - glowR, glowC.y - glowR, glowR * 2.0f, glowR * 2.0f).getSmallestIntegerContainer());
        }

        std::function<juce::Colour()> colourFn, textFn;
        std::function<float()> energyFn;
        Look look;
        Motes motes;
        int n = 18;
        float t = 0.0f, energy = 0.0f, flash = 0.0f, nextFlash = 6.0f;
        juce::Point<float> glowC;
        float glowR = 0.0f;
        bool hasGlow = false, wasOn = true;
        int glowTick = 0;
    };

    // One call at the end of an editor's constructor: the ambient layer goes behind everything
    // (resize it in resized() too) and every slider gets shift = fine.
    inline void finishEditor (juce::Component& editor, Ambient& ambient, const juce::String& pluginName = {})
    {
        if (pluginName.isNotEmpty()) ambient.setLook (lookFor (pluginName));
        editor.addAndMakeVisible (ambient);
        ambient.setBounds (editor.getLocalBounds());
        ambient.toBack();
        decorateSliders (editor);
    }
}
#endif
