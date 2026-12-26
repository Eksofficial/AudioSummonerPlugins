// Cabal: the window's small animations: embers that trail what is sounding, a comet behind a dial's tip with runes when it reaches full,
// and lanes that turn to grain and settle again after Compose or Roll. Off with "Animations" in the gear menu, or with Reduce motion.
#pragma once
#include "CabalPrefs.h"
#include "CabalLook.h"

namespace cnc::ui
{
    inline bool sparksOn() { return prefs::animations() && Host::moves(); }
    inline double sparkNow() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }

    // ---- ignite: a preset draws itself in. 0..1 for the i-th thing to light, `delay` after the load, one every `step`, each over `length` seconds
    inline float lit (const Host& h, int i, double delay, double step, double length) { return (float) juce::jlimit (0.0, 1.0, (sparkNow() - h.ignitedAt - delay - step * i) / length); }
    inline bool igniting (const Host& h) { return sparksOn() && sparkNow() - h.ignitedAt < 2.4; }

    // ---- heat: the colour of an arc by how far along it is
    inline Col heat (float u, bool cold)
    {
        const Col lo (cold ? 0xff1c3a8au : 0xff8c1410u), mid (cold ? 0xff4f98e6u : 0xffee7034u), hi (cold ? 0xffdcf4ffu : 0xffffe8aeu);
        return u < 0.5f ? lo.interpolatedWith (mid, 2 * juce::jmax (0.0f, u)) : mid.interpolatedWith (hi, 2 * juce::jmin (1.0f, u) - 1);
    }

    // ---- embers: small squares that rise, waver and die
    struct Embers
    {
        struct E { float x, y, vx, vy, age, life, size; juce::Colour c; };
        static constexpr size_t kMost = 420;
        std::vector<E> e; juce::Random r; double last = 0;
        void emit (P2 at, Col c, float spread = 2.0f)
        {
            if (e.size() >= kMost) return;
            const float pick = r.nextFloat(); const Col k = pick < 0.22f ? c.interpolatedWith (juce::Colour (0xffffd9a0), 0.7f) : pick < 0.4f ? col (T().accent) : c;
            e.push_back ({ at.x + (r.nextFloat() - 0.5f) * spread, at.y + (r.nextFloat() - 0.5f) * 2, (r.nextFloat() - 0.62f) * 14, -10 - r.nextFloat() * 26, 0, 0.45f + r.nextFloat() * 0.85f, r.nextFloat() < 0.15f ? 3.0f : 2.0f, k });
        }
        // one thrown outwards, from a point on an arc
        void fling (P2 at, P2 out, Col c)
        {
            if (e.size() >= kMost) return; const float sp = 10 + r.nextFloat() * 34;
            e.push_back ({ at.x, at.y, out.x * sp + (r.nextFloat() - 0.5f) * 10, out.y * sp - 12, 0, 0.35f + r.nextFloat() * 0.7f, r.nextFloat() < 0.15f ? 3.0f : 2.0f, c });
        }
        // moves them on; the area to repaint, empty when nothing is or was there
        juce::Rectangle<int> step()
        {
            const double now = sparkNow(); const float dt = (float) juce::jlimit (0.0, 0.08, now - last); last = now; if (e.empty()) return {};
            R area = R (e.front().x, e.front().y, 1, 1);
            for (auto& q : e) { area = area.getUnion (R (q.x - 3, q.y - 3, 7, 7)); q.age += dt; q.x += q.vx * dt; q.y += q.vy * dt; q.vx += (r.nextFloat() - 0.5f) * 90 * dt; area = area.getUnion (R (q.x - 3, q.y - 3, 7, 7)); }
            e.erase (std::remove_if (e.begin(), e.end(), [] (const E& q) { return q.age >= q.life; }), e.end());
            return area.getSmallestIntegerContainer();
        }
        void draw (G& g) const
        {
            for (const auto& q : e)
            {
                const float a = juce::jlimit (0.0f, 1.0f, 1.6f * (1 - q.age / q.life));
                g.setColour (q.c.withAlpha (a * 0.22f)); g.fillRect (R (q.x - q.size, q.y - q.size, 2 * q.size, 2 * q.size));
                g.setColour (q.c.withAlpha (a)); g.fillRect (R (q.x - q.size * 0.5f, q.y - q.size * 0.5f, q.size, q.size));
            }
        }
    };

    // ---- a dial's comet and runes
    struct Comet
    {
        static constexpr int N = 10; static constexpr double kRunes = 1.5;
        std::array<float, N> v {}; bool primed = false, was = false; double full = -1.0e9;
        bool push (float n)      // once a tick: true while there is something to draw
        {
            if (! sparksOn() || ! primed) { primed = true; v.fill (n); full = -1.0e9; return std::exchange (was, false); }
            if (n >= 0.999f && v[N - 1] < 0.999f) full = sparkNow();
            std::rotate (v.begin(), v.begin() + 1, v.end()); v[N - 1] = n;
            bool moving = false; for (float x : v) moving = moving || std::abs (x - n) > 0.001f;
            const bool on = moving || sparkNow() - full < kRunes + 0.1; const bool draw = on || was; was = on; return draw;
        }
        // q: the radius of the dial's ring; a0 and a1: where its sweep starts and how far it goes, clockwise from the top
        void draw (G& g, P2 m, float q, Col c, float a0 = -2.3562f, float a1 = 4.7124f) const
        {
            if (! was) return;
            auto at = [&] (float n, float rad) { const float a = a0 + a1 * n; return P2 (m.x + rad * std::sin (a), m.y - rad * std::cos (a)); };
            for (int i = 1; i < N; ++i)
            {
                const float a = v[(size_t) i - 1], b = v[(size_t) i]; if (std::abs (a - b) < 0.001f) continue; const float w = (float) i / (N - 1);
                juce::Path p; p.addCentredArc (m.x, m.y, q, q, 0, a0 + a1 * juce::jmin (a, b), a0 + a1 * juce::jmax (a, b), true);
                g.setColour (c.withAlpha (0.8f * w)); g.strokePath (p, juce::PathStrokeType (1.5f + 5.5f * w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour (col (T().value, w)); g.fillEllipse (R (1 + 3 * w, 1 + 3 * w).withCentre (at (b, q)));
            }
            const float since = (float) (sparkNow() - full); if (since > (float) kRunes) return;
            g.setColour (c.withAlpha (0.20f * (1 - since / (float) kRunes))); g.drawEllipse (R (2 * q + 5, 2 * q + 5).withCentre (m), 5.0f);
            for (int i = 0; i < 9; ++i)
            {
                const float age = since - 0.09f * (float) i; if (age < 0 || age > 0.75f) continue; const float u = age / 0.75f;
                const float h = std::fmod ((float) i * 0.618034f, 1.0f), k = std::fmod ((float) i * 0.414214f, 1.0f); P2 p = at (h, q + 5 + 9 * u); p.y -= 7 * u;
                juce::Path rune; rune.startNewSubPath (p.x, p.y - 4.5f); rune.lineTo (p.x, p.y + 4.5f);
                rune.startNewSubPath (p.x, p.y - 4 + 3 * k); rune.lineTo (p.x + (h < 0.5f ? 3.5f : -3.5f), p.y - 1.5f + 3 * h);
                rune.startNewSubPath (p.x, p.y + 3 * h); rune.lineTo (p.x + (k < 0.5f ? 3.5f : -3.5f), p.y + 4.5f - 3 * k);
                g.setColour (c.withAlpha (std::sin (3.14159f * u))); g.strokePath (rune, juce::PathStrokeType (1.5f));
            }
        }
    };

    // ---- lanes to grain and back. The timeline writes `last`; Compose and Roll call ask() before the new sound is read
    struct Grain
    {
        static constexpr int N = 150; static constexpr double kTime = 0.9;
        using Line = std::vector<P2>;
        std::array<Line, kLayers> last, from, to; double at = 0; unsigned mask = 0;
        void ask (int layer) { if (! sparksOn()) return; from = last; mask = layer < 0 ? (1u << kLayers) - 1 : 1u << layer; at = sparkNow(); }
        float part() const { return (float) juce::jlimit (0.0, 1.0, (sparkNow() - at) / kTime); }
        static Line even (const Line& p)      // N points at equal steps along the line
        {
            if (p.size() < 2) return {}; std::vector<float> d (p.size(), 0); for (size_t i = 1; i < p.size(); ++i) d[i] = d[i - 1] + p[i].getDistanceFrom (p[i - 1]);
            Line out; size_t k = 1; for (int j = 0; j < N; ++j) { const float s = d.back() * (float) j / (N - 1); while (k + 1 < p.size() && d[k] < s) ++k; const float w = (s - d[k - 1]) / juce::jmax (1.0e-6f, d[k] - d[k - 1]); out.push_back (p[k - 1] + (p[k] - p[k - 1]) * w); }
            return out;
        }
        void draw (G& g) const
        {
            const float u = part();
            for (int l = 0; l < kLayers; ++l)
            {
                if (! (mask >> l & 1)) continue; const Line& a = from[(size_t) l].empty() ? to[(size_t) l] : from[(size_t) l]; const Line& b = to[(size_t) l].empty() ? a : to[(size_t) l]; if (a.empty()) continue;
                const Col k = slotPage (l); const bool gone = to[(size_t) l].empty(); juce::Random r (1 + l);
                for (int j = 0; j < N; ++j)
                {
                    const float sx = r.nextFloat() - 0.5f, sy = r.nextFloat() - 0.5f, late = r.nextFloat();
                    float e = juce::jlimit (0.0f, 1.0f, (u - late * 0.3f) / 0.7f); e = e * e * (3 - 2 * e); const float m = std::sin (3.14159f * e);
                    const P2 p = a[(size_t) j] + (b[(size_t) j] - a[(size_t) j]) * e + P2 (sx * 70 * m, sy * 34 * m);
                    g.setColour ((late > 0.86f ? col (T().value) : k).withAlpha (gone ? 1 - e : 1.0f)); g.fillRect (R (p.x - 1.2f, p.y - 1.2f, 2.4f, 2.4f));
                }
            }
        }
    };
}
