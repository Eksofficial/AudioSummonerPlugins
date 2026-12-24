#pragma once
// Conclave: light for the dark displays. A buffer of linear light for each display: strokes add up, bright ones leave an afterglow, the sum blooms and
// a tone curve takes it to a white-hot core. Positions and widths are window pixels at 100 %; the buffer follows the window's scale (half of it from 170 %).
// One frame:   if (L.begin (g, r, beat, key, still)) { L.line (...); L.point (...); }   L.show (g);   then words on top.
// begin() is true once for each tick of the window, so an extra repaint draws the last picture again and never ages the light.
#include "ConclaveColours.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>
#include <vector>

namespace cnc::ui
{
    struct Lux                                                                             // a colour of light, linear, 1 = the full colour; over 1 it burns white
    {
        float r = 0, g = 0, b = 0;
        Lux operator* (float k) const { return { r * k, g * k, b * k }; } Lux operator+ (Lux o) const { return { r + o.r, g + o.g, b + o.b }; } Lux to (Lux o, float t) const { return *this * (1 - t) + o * t; }
    };
    struct Tint { Lux main, deep, warm, hot, pale; explicit Tint (juce::Colour); Tint() = default; };   // a layer's colour as light: itself, darker and fuller, half way to pale, nearly white, and the pale dust. One accent and pale light, no other hue

    class Light
    {
    public:
        using P2 = juce::Point<float>; using R = juce::Rectangle<float>;
        Light(); ~Light(); Light (const Light&) = delete; Light& operator= (const Light&) = delete;
        // still: what lies behind the light and does not move, drawn again only when the size or key changes. trail: seconds an afterglow takes to fall to a tenth.
        bool begin (juce::Graphics&, R where, int beat, std::uint64_t key, const std::function<void (juce::Graphics&)>& still, float trail = 0.35f, float after = 0.55f);
        void show (juce::Graphics&, float bloom = 1.0f);
        bool busy() const { return glowing; }                                              // an afterglow is still to be seen
        void drop();                                                                       // gives the memory back; the next begin() starts afresh
        static void dropAll (const void* window);                                          // every buffer drawn in this window; when its page closes
        void owner (const void* c) { window = c; }
        float dt() const { return seconds; }                                               // since the last frame, for what flies

        void line (P2 a, P2 b, Lux, float a0 = 1, float a1 = 1, float width = 1);          // strengths at its ends
        void poly (const P2*, int n, Lux, float strength = 1, float width = 1, float taper = 0);      // taper: the part of each end that thins away to nothing
        void poly (const P2*, const float* strength, int n, Lux, float width = 1);
        void ribbon (const P2* a, const P2* b, int n, Lux, float atA, float atB, float taper = 0);    // light between two curves over the same x, rising
        void drape (const P2* top, int n, float base, Lux, float strength, float taper = 0);          // light hanging from a curve down (or up) to base
        void streak (float x, float y0, float y1, Lux, float a0, float a1, float width = 1);          // upright
        void point (P2, float radius, Lux, float strength = 1);
        void haze (P2, float rx, float ry, Lux, float strength);                            // broad and faint: goes straight into the bloom
        int columns() const { return bw; } float scale() const { return sc; }

    private:
        struct Level { int w = 0, h = 0, stride = 0; std::vector<std::uint16_t> d; void size (int, int); void none() { w = h = 0; std::vector<std::uint16_t>().swap (d); } std::uint16_t* row (int y) { return d.data() + (size_t) ((y + 1) * stride + 4); } void edges(); };
        void seg (float x0, float y0, float x1, float y1, const std::uint16_t* c, float a0, float a1, float w);
        void age (float k, float after); void bloomUp(); void output (float bloom);
        Level now, trail, l2, l4, l8, l16, tmp, spread; std::array<std::vector<std::uint16_t>, 3> sum; std::vector<std::uint16_t> half, vert, glow; std::vector<std::uint8_t> under; std::vector<std::uint64_t> lit, old, was; std::uint64_t sumLit[3] {}, sumSharp[3] {};     // which 32-pixel cells of a row hold light: the rest costs nothing
        juce::Image ground, out; R area; int bw = 0, bh = 0, pw = 0, ph = 0, k = 1, beatAt = -1; float sc = 1, z = 0, seconds = 0; std::uint64_t keyAt = 0; bool glowing = false, fresh = true, dirty = false, hazy = false; const void* window = nullptr;
    };

    // a small scope: the wave lit from its axis, its last sweeps fading behind it; a thin line at rest. level 0..1. Words and frames are the caller's
    void lightScope (Light&, juce::Graphics&, juce::Rectangle<float> box, const float* y, int n, float peak, const Tint&, float level, int beat, std::uint32_t inset, bool still = true);

    // a line of dots that lifts where there is something to show: evenly spaced with a little disorder, so that it has no holes; few of them fly far;
    // quick to rise, slow to sink. Height and direction come from the caller (0 = at rest, 1 or -1 = as far as a dot can go), never from a wave of its own.
    inline float reachOf (float chance) { return 0.05f + 0.95f * chance * chance * chance * std::sqrt (juce::jmax (0.0f, chance)); }
    struct Dots
    {
        static constexpr int N = 240; struct D { float u = 0, reach = 0, size = 0, taper = 0, y = 0; }; std::array<D, N> d {}; bool made = false;
        void make() { std::uint32_t s = 77; auto rnd = [&s] { s = s * 1664525u + 1013904223u; return (float) (s >> 8) / 16777216.0f; }; for (int i = 0; i < N; ++i) { auto& q = d[(size_t) i]; q.u = ((float) i + rnd()) / N; const float t = juce::jlimit (0.0f, 1.0f, juce::jmin (q.u, 1 - q.u) * 5); q.taper = t * t * (3 - 2 * t); q.reach = reachOf (rnd()); q.size = 0.5f + 0.5f * rnd(); } made = true; }
        template <class T, class F> void step (float dt, T&& target, F&& each) { if (! made) make(); const float up = 1 - std::exp (-dt / 0.025f), down = 1 - std::exp (-dt / 0.18f); for (auto& q : d) { const float to = target (q) * q.taper; q.y += (to - q.y) * (std::abs (to) > std::abs (q.y) ? up : down); if (std::abs (q.y) < 0.0005f && to == 0) q.y = 0; each (q); } }
    };

    // a floor in perspective: u across 0..1, d into the picture 0 (at the viewer) .. 1 (nearly at the horizon), up in pixels at the viewer. size: how large and how soft a dot is there
    struct Floor
    {
        juce::Rectangle<float> r; float horizon = 0.3f, deep = 3.6f, spread = 1.5f, focus = 0.35f;      // horizon: of the height; deep: how many times smaller the far edge is, less one
        float scale (float d) const { return 1 / (1 + deep * d); } juce::Point<float> at (float u, float d, float up) const { const float s = scale (d), y0 = r.getY() + r.getHeight() * horizon; return { r.getCentreX() + (u - 0.5f) * r.getWidth() * spread * s, y0 + (r.getBottom() + 14 - y0) * s - up * s }; }
        float size (float d, float near) const { const float blur = juce::jmax (0.0f, focus - d) / focus; return near * scale (d) * (0.8f + 0.9f * blur * blur); } float fade (float d) const { const float blur = juce::jmax (0.0f, focus - d) / focus; return 1 - 0.72f * blur; }
    };

    // small things thrown by energy, which fall back: a fixed number, the oldest gives way
    struct Motes
    {
        struct M { float x = 0, y = 0, vx = 0, vy = 0, life = 0, fade = 1, size = 1; int tag = 0; }; std::array<M, 420> m {}; int at = 0; std::uint32_t seed = 1;
        float rnd() { seed = seed * 1664525u + 1013904223u; return (float) (seed >> 8) / 16777216.0f; }
        M& add (float x, float y, float vx, float vy, float seconds, float size) { auto& q = m[(size_t) at]; q = { x, y, vx, vy, 1, 1 / juce::jmax (0.05f, seconds), size, 0 }; at = (at + 1) % (int) m.size(); return q; }
        template <class F> void step (float dt, F&& each) { for (auto& q : m) if (q.life > 0) { q.life -= q.fade * dt; if (q.life > 0) each (q); } }
        bool any() const { for (const auto& q : m) if (q.life > 0) return true; return false; } void clear() { for (auto& q : m) q.life = 0; }
    };
}
