// Cabal: RITES, Flight. The room from above with you in the middle: one stroke of the mouse is the path a sound flies, with the hand's own speed.
// Ember where it comes nearer (the pitch rises), cool blue where it leaves. The rings are the sound waves: tight ahead of it, wide behind, which is Doppler.
#include "CabalEditor.h"
#include "CabalFlight.h"
#include "CabalMaterials.h"

namespace cnc::ui
{
    namespace
    {
        int who = 0;                                                                        // 0: the path all share; 1..8: the layer whose offsets are shown
        bool hearIt = true;                                                                 // a finished stroke plays at once
        const Tint& near_() { static const Tint t (col (kPageTint[4])); return t; } const Tint& away() { static const Tint t (col (Scr().trace)); return t; }

        const char* const kShape[8] = { "Fly-by", "Swoop", "Circle", "Spiral in", "Figure eight", "Zigzag", "Boomerang", "Incoming" };
        void shapeOf (int k, Flight& f)
        {
            f.n = 0; f.p = {}; auto add = [&f] (float x, float y, float t) { f.p[(size_t) f.n++] = { x, y, t }; }; const float pi2 = 6.2831853f;
            switch (k)
            {
                case 0: add (-30, 2, 0); add (0, 2, 0.5f); add (30, 2, 1); f.seconds = 3; break;
                case 1: add (-20, 24, 0); add (-9, 11, 0.24f); add (0.8f, 1.6f, 0.5f); add (9, -5, 0.72f); add (24, -9, 1); f.seconds = 2.4f; break;
                case 2: for (int i = 0; i <= 16; ++i) { const float t = (float) i / 16; add (4 * std::sin (pi2 * t), 4 * std::cos (pi2 * t), t); } f.seconds = 4; break;
                case 3: for (int i = 0; i <= 40; ++i) { const float t = (float) i / 40, r = 1 + 15 * (1 - t) * (1 - t); add (r * std::sin (3 * pi2 * t), r * std::cos (3 * pi2 * t), t); } f.seconds = 5; break;
                case 4: for (int i = 0; i <= 24; ++i) { const float t = (float) i / 24; add (9 * std::sin (pi2 * t), 1.2f + 4.5f * std::sin (2 * pi2 * t), t); } f.seconds = 5; break;
                case 5: for (int i = 0; i < 9; ++i) add (-16 + 4 * (float) i, i % 2 ? 9.0f : -2.5f, (float) i / 8); f.seconds = 4; break;
                case 6: for (int i = 0; i <= 16; ++i) { const float t = (float) i / 16, a = pi2 * (t - 0.10f * std::sin (pi2 * t)); add (7 * std::sin (a) + 1, 1.5f + 9 * (1 - std::cos (a)), t); } f.seconds = 3; break;
                default: for (int i = 0; i < 8; ++i) { const float t = (float) i / 7; add (6 * (1 - t), 1.2f + 60 * (1 - t * t * (1.6f - 0.6f * t)), t); } f.seconds = 2.2f; break;
            }
        }
        std::uint64_t keyOf (const Flight& f)
        {
            std::uint64_t k = (std::uint64_t) (f.n * 64 + f.layers * 3 + (f.reverse ? 1 : 0) + (f.on ? 2 : 0) + f.hitLayers * 5); for (float v : { f.seconds, f.speed, f.distance }) k = stir (k, v);
            for (int i = 0; i < f.n; ++i) { const auto& p = f.p[(size_t) i]; k = stir (stir (stir (k, p.x), p.y), p.t); } for (const auto& l : f.layer) { k = stir (stir (stir (stir (k, l.time), l.angle), l.distance), (float) l.n); for (int i = 0; i < l.n; ++i) { const auto& p = l.p[(size_t) i]; k = stir (stir (stir (k, p.x), p.y), p.t); } } return k;
        }

        // what the pictures need to know of a path, worked out when it changes
        struct Facts
        {
            static constexpr int N = 240; std::uint64_t key = 0; std::array<FlightXY, N + 1> p {}; std::array<float, N + 1> far {}, toward {}, speed {}; std::array<std::array<FlightXY, 61>, kLayers> own {}; std::array<bool, kLayers> apart {}; float dur = 1, hitAt = 0, nearest = 0, fastest = 0, up = 0, down = 0, reach = 12; FlightXY hit;
            void look (const Flight& f, std::uint64_t k)
            {
                if (k == key) return; key = k; if (f.n < 1) { reach = 12; return; } dur = (float) flightSeconds (f); reach = 3; auto fit = [this] (FlightXY q) { reach = juce::jmax (reach, std::abs (q.y) * 1.10f, std::abs (q.x) / 1.6f); }; for (int i = 0; i <= N; ++i) { p[(size_t) i] = flightAt (f, -1, dur * (double) i / N, nullptr); far[(size_t) i] = (float) flightFar (p[(size_t) i]); fit (p[(size_t) i]); }
                fastest = up = down = 0; const float dt = dur / N; for (int i = 0; i <= N; ++i) { const int a = juce::jmax (0, i - 1), b = juce::jmin ((int) N, i + 1); const float s = dt * (float) (b - a); speed[(size_t) i] = std::hypot (p[(size_t) b].x - p[(size_t) a].x, p[(size_t) b].y - p[(size_t) a].y) / s; toward[(size_t) i] = -(far[(size_t) b] - far[(size_t) a]) / s; fastest = juce::jmax (fastest, speed[(size_t) i]); const float st = pitch (toward[(size_t) i]); up = juce::jmax (up, st); down = juce::jmin (down, st); }
                hitAt = flightHit (f); hit = flightAt (f, -1, dur * hitAt, nullptr); nearest = (float) flightFar (hit);
                for (int l = 0; l < kLayers; ++l) { const auto& y = f.layer[(size_t) l]; apart[(size_t) l] = ((f.layers >> l) & 1) && (y.n > 0 || y.angle != 0 || y.distance != 0); if (apart[(size_t) l]) for (int i = 0; i <= 60; ++i) { own[(size_t) l][(size_t) i] = flightAt (f, l, y.time + dur * (double) i / 60, nullptr); fit (own[(size_t) l][(size_t) i]); } }
            }
            static float pitch (float v) { return 12 * std::log2 ((float) kSoundSpeed / juce::jmax (30.0f, (float) kSoundSpeed - v)); }      // metres a second towards you, as semitones
        };

        struct Sky
        {
            explicit Sky (Host& x) : h (x)
            {
                std::uint32_t s = 5; auto rnd = [&s] { s = s * 1664525u + 1013904223u; return (float) (s >> 8) / 16777216.0f; }; for (int i = 0; i < kDots; ++i) { auto& d = dot[(size_t) i]; d.x = ((float) (i % kAcross) + 0.5f + 0.7f * (rnd() - 0.5f)) / kAcross; d.y = ((float) (i / kAcross) + 0.5f + 0.7f * (rnd() - 0.5f)) / kDown; d.size = 0.75f + 0.5f * rnd(); }
            }
            Host& h; Facts facts; FlightRecorder rec; std::vector<P2> stroke; float reach = 12; bool drawing = false, hitHeld = false, moved = false; int held = -1, over = -1; R box; P2 mouse;
            static constexpr int kAcross = 46, kDown = 27, kDots = kAcross * kDown; struct Dot { float x = 0, y = 0, size = 1, ox = 0, oy = 0, heat = 0; }; std::array<Dot, kDots> dot {};
            struct Wave { P2 at; float age = 9, strength = 0; }; std::array<Wave, 12> wave {}; int nextWave = 0; float untilWave = 0, shock = 9, was = -1; std::array<std::array<P2, 16>, kLayers + 1> tail {}; std::array<int, kLayers + 1> tails {};

            const Flight& f() const { return h.st().flight; }
            float unit() const { return (box.getHeight() / 2 - 20) / reach; } P2 mid() const { return box.getCentre(); }
            P2 px (FlightXY q) const { return { mid().x + q.x * unit(), mid().y - q.y * unit() }; } FlightXY metres (P2 q) const { return { (q.x - mid().x) / unit(), (mid().y - q.y) / unit() }; }
            int editing() const { return who > 0 && f().layer[(size_t) (who - 1)].n > 0 ? who - 1 : -1; }          // the layer whose own path the mouse draws, or -1
            // a drawn point as it is flown, and back
            FlightXY flown (float x, float y, int l) const { Flight one; one.distance = f().distance; one.n = 1; one.p[0] = { x, y, 0 }; if (l < 0) return flightAt (one, -1, 0, nullptr); one.layer[0].angle = f().layer[(size_t) l].angle; one.layer[0].distance = f().layer[(size_t) l].distance; return flightAt (one, 0, 0, nullptr); }
            FlightXY drawn (FlightXY q, int l) const
            {
                q.x /= f().distance; q.y /= f().distance; if (l >= 0) { const auto& y = f().layer[(size_t) l]; const float r = std::hypot (q.x, q.y); float r0 = r; for (int i = 0; i < 6; ++i) r0 = juce::jmax (0.0f, r - y.distance * r0 / std::sqrt (r0 * r0 + 1)); if (r > 0.001f) { q.x *= r0 / r; q.y *= r0 / r; } const float a = -y.angle * kFlightPi / 180, c = std::cos (a), s = std::sin (a); q = { q.x * c + q.y * s, q.y * c - q.x * s }; }
                return { juce::jlimit (-100.0f, 100.0f, q.x), juce::jlimit (-100.0f, 100.0f, q.y) };
            }
            int count() const { const int l = editing(); return l < 0 ? f().n : f().layer[(size_t) l].n; } FlightPt point (int i) const { const int l = editing(); return l < 0 ? f().p[(size_t) i] : f().layer[(size_t) l].p[(size_t) i]; }
            int at (P2 q) const { int best = -1; float d = 9; for (int i = 0; i < count(); ++i) { const auto p = point (i); if (const float e = px (flown (p.x, p.y, editing())).getDistanceFrom (q); e < d) { d = e; best = i; } } return best; }
            template <class F> void edit (F&& change) { h.edit ([&] (State& s) { change (s.flight); }); }

            std::uint64_t key() { const auto k = keyOf (f()); facts.look (f(), k); if (! drawing && held < 0 && ! hitHeld) { reach += (facts.reach - reach) * 0.22f; if (std::abs (facts.reach - reach) < 0.01f * reach) reach = facts.reach; } auto q = stir (k, reach) * 13 + (std::uint64_t) (over + 2 + 100 * who); return drawing ? q + stroke.size() * 7919 : q; }

            void still (G& g, R r)
            {
                box = r; const float u = unit(); const P2 m = mid(); float step = 100; for (float s : { 1.0f, 2.0f, 5.0f, 10.0f, 20.0f, 50.0f }) if (reach / s < 4.5f) { step = s; break; }
                for (float d = step; d * u < r.getWidth() * 0.62f; d += step) { g.setColour (col (Scr().line2, 0.55f)); g.drawEllipse (R (2 * d * u, 2 * d * u).withCentre (m), 0.8f); if (const P2 t (m.x + d * u * 0.7071f, m.y + d * u * 0.7071f); r.reduced (16, 12).contains (t)) { const R b = R (34, 13).withCentre (t); g.setColour (col (T().inset)); g.fillRect (b); text (g, Str (juce::roundToInt (d)) + " m", b, mono (9.5f), col (Scr().muted), Just::centred); } }
                g.setColour (col (Scr().line, 0.6f)); g.fillRect (R (m.x - 0.4f, r.getY(), 0.8f, r.getHeight())); g.fillRect (R (r.getX(), m.y - 0.4f, r.getWidth(), 0.8f)); const auto w = plex (10.5f, 2); const Col c = col (Scr().text2); text (g, "FRONT", R (m.x + 6, r.getY() + 5, 50, 13), w, c); text (g, "BEHIND", R (m.x + 6, r.getBottom() - 18, 50, 13), w, c); text (g, "LEFT", R (r.getX() + 9, m.y - 17, 40, 13), w, c); text (g, "RIGHT", R (r.getRight() - 49, m.y - 17, 40, 13), w, c, Just::centredRight);
            }
            void strokes (Light& L, R r)
            {
                box = r; const auto& V = h.v.flight; const float dt = L.dt(); const bool flying = h.sounding && V.on && V.progress >= 0 && V.progress < 1; const P2 m = mid(); const float u = unit(); static const Tint pale (juce::Colours::white); std::uint32_t moving = 0;
                struct Fly { P2 at, go; float level; int layer; }; std::array<Fly, kLayers> fly; int n = 0; auto put = [&] (int l, float x, float y, float level) { const P2 q = px ({ x, y }); auto& t = tail[(size_t) l]; int& k = tails[(size_t) l]; const P2 from = k > 0 ? t[0] : q; if (from.getDistanceFrom (q) > r.getWidth() * 0.6f) k = 0; for (int i = juce::jmin (15, k); i > 0; --i) t[(size_t) i] = t[(size_t) (i - 1)]; t[0] = q; k = juce::jmin (16, k + 1); fly[(size_t) n++] = { q, q - from, level, l }; moving |= 1u << l; };
                if (flying) { for (int l = 0; l < kLayers; ++l) if (V.layer[(size_t) l].moving && h.engineOf (l) < kEngines) put (l, V.layer[(size_t) l].x, V.layer[(size_t) l].y, juce::jlimit (0.0f, 1.0f, 1 + juce::Decibels::gainToDecibels (V.layer[(size_t) l].level, -48.0f) / 48)); if (n == 0) { put (0, V.x, V.y, 0.5f); } }
                for (int l = 0; l <= kLayers; ++l) if (! (moving & (1u << l))) tails[(size_t) l] = 0;

                // the field: combed by what flies past, and lit by it
                const float back = std::exp (-dt * 4.5f), cool = std::exp (-dt * 2.6f); if (shock < 1.2f) shock += dt; const float front = shock * 420;
                for (auto& d : dot)
                {
                    const P2 q (r.getX() + d.x * r.getWidth(), r.getY() + d.y * r.getHeight()); d.ox *= back; d.oy *= back; d.heat *= cool;
                    for (int i = 0; i < n; ++i) { const auto& y = fly[(size_t) i]; const float dx = q.x - y.at.x, dy = q.y - y.at.y, e = dx * dx + dy * dy; if (e > 8100) continue; const float w = (1 - e / 8100) * (1 - e / 8100); d.heat = juce::jmax (d.heat, w * (0.35f + 0.65f * y.level)); d.ox += y.go.x * w * 0.22f; d.oy += y.go.y * w * 0.22f; }
                    if (shock < 0.9f) { const P2 c = px (facts.hit); const float dx = q.x - c.x, dy = q.y - c.y, e = std::sqrt (dx * dx + dy * dy) + 1, w = 1 - std::abs (e - front) / 26; if (w > 0) { const float s = w * (1 - shock / 0.9f); d.heat = juce::jmax (d.heat, s); d.ox += dx / e * 6 * s; d.oy += dy / e * 6 * s; } }
                    const float far_ = std::hypot (d.ox, d.oy), lim = far_ > 20 ? 20 / far_ : 1.0f; L.point (q + P2 (d.ox, d.oy) * lim, d.size * 1.25f, d.heat > 0.05f ? near_().warm : away().main, 0.16f + 1.0f * d.heat);
                }

                // the waves it sends out: a picture of Doppler, slower than sound so that it can be seen
                if (flying) { untilWave -= dt; if (untilWave <= 0 && n > 0) { untilWave = 0.12f; int loud = 0; for (int i = 1; i < n; ++i) if (fly[(size_t) i].level > fly[(size_t) loud].level) loud = i; wave[(size_t) nextWave] = { fly[(size_t) loud].at, 0, 0.35f + 0.65f * fly[(size_t) loud].level }; nextWave = (nextWave + 1) % (int) wave.size(); } }
                const float spread = juce::jlimit (90.0f, 330.0f, 1.5f * facts.fastest * u); for (auto& w : wave) if (w.age < 1.3f) { w.age += dt; const float a = 1 - w.age / 1.3f; if (a > 0) circle (L, w.at, 3 + spread * w.age, near_().main, 0.17f * a * a * w.strength, 1.1f); }

                // the path
                if (f().n > 0)
                {
                    std::array<P2, Facts::N + 1> p; std::array<float, Facts::N + 1> a, b; const float now = flying ? juce::jlimit (0.0f, 1.0f, V.progress * V.seconds / juce::jmax (0.05f, facts.dur)) * Facts::N : -999.0f, dim = (f().on ? 1.0f : 0.5f) * (editing() >= 0 ? 0.5f : 1.0f); const float mean = juce::jmax (0.1f, facts.fastest);
                    for (int i = 0; i <= Facts::N; ++i) { p[(size_t) i] = px (facts.p[(size_t) i]); const float slow = 1 - facts.speed[(size_t) i] / mean, since = now - (float) i, lit = since >= 0 && since < 60 ? 0.6f * (1 - since / 60) * (1 - since / 60) : 0.0f, s = dim * (0.30f + 0.18f * slow) + lit, k = juce::jlimit (0.0f, 1.0f, 0.5f + 4 * facts.toward[(size_t) i] / juce::jmax (1.0f, facts.speed[(size_t) i])); a[(size_t) i] = s * k; b[(size_t) i] = s * (1 - k); }
                    L.poly (p.data(), a.data(), Facts::N + 1, near_().main, 2.0f); L.poly (p.data(), b.data(), Facts::N + 1, away().main, 1.8f); for (int l = 0; l < kLayers; ++l) if (facts.apart[(size_t) l]) { std::array<P2, 61> o; for (int i = 0; i <= 60; ++i) o[(size_t) i] = px (facts.own[(size_t) l][(size_t) i]); L.poly (o.data(), 61, tint (l).main, l == who - 1 ? 0.42f : 0.20f, 1.4f, 0.1f); }
                    for (int i = 0; i < 24; ++i) { const auto& q = p[(size_t) (i * Facts::N / 24)]; L.point (q, 1.8f, pale.pale, 0.35f * dim); }                    // even steps of time: close together where it is slow
                    { const P2 e = p[Facts::N], d = p[Facts::N] - p[Facts::N - 4]; const float len = std::hypot (d.x, d.y); if (len > 0.5f) { const P2 v = d / len; const P2 side (-v.y, v.x); L.line (e, e - v * 9.0f + side * 5.0f, away().hot, 0.6f * dim, 0.2f * dim, 1.6f); L.line (e, e - v * 9.0f - side * 5.0f, away().hot, 0.6f * dim, 0.2f * dim, 1.6f); } L.point (p[0], 3.5f, near_().hot, 0.5f * dim); }
                    // the hit
                    const P2 c = px (facts.hit); const float t = V.progress * V.seconds; if (flying) { if (was >= 0 && was < V.hit && t >= V.hit && t - was < 0.5f) shock = 0; was = t; } else was = -1; const float s = shock < 0.9f ? (1 - shock / 0.9f) : 0; L.line (m, c, near_().main, 0.05f + 0.5f * s, 0.30f * dim + 0.7f * s, 1.2f); for (int i = 0; i < 8; ++i) { const float q = 0.785398f * (float) i, in = 9, out = (i % 2 ? 13.0f : 17.0f) + 10 * s; const P2 v (std::cos (q), std::sin (q)); L.line (c + v * in, c + v * out, near_().hot, 0.55f * dim + s, 0.05f, 1.3f); } if (s > 0) { circle (L, c, 4 + front, near_().hot, 0.55f * s * s, 2.2f); circle (L, c, 4 + front * 0.72f, near_().main, 0.40f * s * s, 1.6f); L.haze (c, 90, 90, near_().main, 0.16f * s * s); }
                }
                if (drawing && stroke.size() > 1) { L.poly (stroke.data(), (int) stroke.size(), near_().main, 0.55f, 2.2f); L.poly (stroke.data(), (int) stroke.size(), near_().hot, 0.35f, 1.2f); L.point (stroke.back(), 9, near_().main, 0.8f); L.point (stroke.back(), 3, near_().hot, 1.6f); }

                // what flies
                for (int i = 0; i < n; ++i) { const auto& y = fly[(size_t) i]; const auto& t = tint (y.layer); std::array<float, 16> a; const int k = tails[(size_t) y.layer]; for (int j = 0; j < k; ++j) { const float x = 1 - (float) j / 16; a[(size_t) j] = 0.7f * x * x; } if (k > 1) { L.poly (tail[(size_t) y.layer].data(), a.data(), k, t.main, 4.5f); L.poly (tail[(size_t) y.layer].data(), a.data(), k, t.hot, 1.7f); } L.point (y.at, 9 + 5 * y.level, t.main, 0.5f + 0.7f * y.level); L.point (y.at, 3.4f, t.hot, 1.2f + 1.0f * y.level); L.haze (y.at, 46, 46, t.main, 0.05f + 0.09f * y.level); }

                // you: each ear lit by its speaker
                const float lv[2] = { ear (0), ear (1) }; for (int e = 0; e < 2; ++e) { const float side = e ? 1.0f : -1.0f; L.point ({ m.x + side * 11, m.y }, 5.5f, near_().main, 0.15f + 1.1f * lv[e]); L.haze ({ m.x + side * 22, m.y }, 26, 20, near_().main, 0.10f * lv[e]); }
            }
            float ear (int c) const { return h.sounding ? juce::jlimit (0.0f, 1.0f, 1 + juce::Decibels::gainToDecibels (h.v.speaker[(size_t) c], -48.0f) / 48) : 0; }
            static void circle (Light& L, P2 c, float rad, Lux x, float s, float w) { std::array<P2, 49> p; for (int i = 0; i <= 48; ++i) { const float a = 0.1308997f * (float) i; p[(size_t) i] = { c.x + rad * std::cos (a), c.y + rad * std::sin (a) }; } L.poly (p.data(), 49, x, s, w); }
            static const Tint& tint (int l) { static std::array<Tint, kLayers> t; static bool made = false; if (! made) { made = true; for (int i = 0; i < kLayers; ++i) t[(size_t) i] = Tint (slotCol (i)); } return t[(size_t) juce::jlimit (0, kLayers - 1, l)]; }

            void words (G& g, R r)
            {
                const P2 m = mid(); g.setColour (col (T().inset)); g.fillEllipse (R (20, 20).withCentre (m)); g.setColour (col (Scr().text)); g.drawEllipse (R (19, 19).withCentre (m), 1.5f); juce::Path e; e.addTriangle (m.x - 4, m.y - 9.5f, m.x + 4, m.y - 9.5f, m.x, m.y - 15); g.fillPath (e);
                const int n = count(); if (n == 0 && ! drawing) { text (g, "Draw how the sound moves round you.", R (r.getX(), r.getY() + 70, r.getWidth(), 28), plex (19, 2), col (Scr().text), Just::centred); text (g, "One stroke is one flight, at the speed of your hand. Or take a shape on the right.", R (r.getX(), r.getY() + 98, r.getWidth(), 18), plex (12.5f), col (Scr().text2), Just::centred); return; }
                if (! drawing && (n <= 24 || over >= 0)) for (int i = 0; i < n; ++i) { const auto p = point (i); const P2 c = px (flown (p.x, p.y, editing())); const bool on = i == over || i == held; const float s = on ? 9.0f : 5.5f; g.setColour (on ? col (Scr().accentText) : col (T().inset)); g.fillEllipse (R (s, s).withCentre (c)); g.setColour (on ? col (Scr().text) : col (Scr().text2)); g.drawEllipse (R (s, s).withCentre (c), 1.1f); }
                if (n > 0 && f().n > 0) { const P2 c = px (facts.hit); const Str s = "Hit " + Str (facts.hitAt * facts.dur, 2) + " s"; const float w = wide (s, mono (11)) + 12; R b (c.x + 18, c.y - 26, w, 17); if (b.getRight() > r.getRight() - 6) b.setX (c.x - 18 - w); b.setY (juce::jlimit (r.getY() + 24, r.getBottom() - 24, b.getY())); g.setColour (col (T().inset, 0.8f)); g.fillPath (tile (b, 3)); text (g, s, b, mono (11), col (Scr().accentText), Just::centred); }
                if (h.sounding && h.v.flight.progress >= 0) text (g, Str (juce::roundToInt (h.v.flight.speed)) + " m/s", R (r.getRight() - 90, r.getY() + 6, 80, 14), mono (11), col (Scr().text2), Just::centredRight);
                text (g, "ember: coming nearer, pitch up", R (r.getX() + 9, r.getY() + 6, 200, 14), plex (11), col (Scr().accentText)); text (g, "blue: leaving, pitch down", R (r.getX() + 9, r.getY() + 21, 200, 14), plex (11), col (Scr().trace));
            }
            void play() { if (! f().on) edit ([] (Flight& q) { q.on = true; }); h.p.playGesture (true); }
            void press (const juce::MouseEvent& e, int w)
            {
                mouse = e.position; if (w == 4) { over = at (mouse); return; }
                if (w == 3) { change (e); return; }
                if (w == 0)
                {
                    moved = hitHeld = drawing = false; held = -1; if (e.mods.isPopupMenu()) { menu (e); return; } if (! e.mods.isShiftDown()) { held = at (mouse); hitHeld = held < 0 && f().n > 1 && px (facts.hit).getDistanceFrom (mouse) < 15; } if (held >= 0 || hitHeld) return;
                    stroke.assign (1, mouse); rec.begin(); const auto q = drawn (metres (mouse), editing()); rec.add (q.x, q.y, juce::Time::getMillisecondCounterHiRes()); drawing = true; return;
                }
                if (w == 1)
                {
                    if (e.getDistanceFromDragStart() > 3) moved = true; if (! moved) return; const auto q = drawn (metres (mouse), editing());
                    if (drawing) { rec.add (q.x, q.y, juce::Time::getMillisecondCounterHiRes()); if (stroke.back().getDistanceFrom (mouse) > 1.5f && stroke.size() < 4000) stroke.push_back (mouse); return; }
                    if (held >= 0) { const int i = held, l = editing(); edit ([i, l, q] (Flight& x) { auto& p = l < 0 ? x.p[(size_t) i] : x.layer[(size_t) l].p[(size_t) i]; p.x = q.x; p.y = q.y; }); const auto z = metres (mouse); h.status = "Point " + Str (i + 1) + ": " + Str (std::hypot (z.x, z.y), 1) + " m away."; return; }
                    if (hitHeld && f().n > 1) { int best = 0; float d = 1.0e9f; for (int i = 0; i <= Facts::N; ++i) if (const float c = px (facts.p[(size_t) i]).getDistanceFrom (mouse); c < d) { d = c; best = i; } setHit ((float) best / Facts::N); }
                    return;
                }
                if (drawing) { drawing = false; if (moved) finish(); else h.status = "Hold the button and draw: one stroke is one flight."; } else if (held >= 0 && ! moved) h.status = "Drag a point to move it; double-click takes it away."; held = -1; hitHeld = false;
            }
            void setHit (float to) { Flight x = f(); if (! setFlightHit (x, to)) { h.status = "The nearest moment is an end of the path, so the hit cannot be moved."; return; } edit ([&x] (Flight& q) { q = x; }); h.status = "It passes you " + Str (to * facts.dur, 2) + " s after the start."; }
            void finish()
            {
                Flight x; const int l = editing(); if (! rec.finish (x)) return;
                if (l < 0) edit ([&x] (Flight& q) { q.n = x.n; q.p = x.p; q.seconds = x.seconds; q.on = true; }); else edit ([&x, l] (Flight& q) { ownFrom (q.layer[(size_t) l], x); q.on = true; });
                h.status = "A flight of " + Str ((float) flightSeconds (f()), 2) + " s. Drag its points, or draw again for another."; if (hearIt) play();
            }
            static void ownFrom (FlightLayer& y, const Flight& x) { y.n = kFlightOwn; for (int i = 0; i < y.n; ++i) { const float t = (float) i / (float) (kFlightOwn - 1); const auto q = flightPath (x.p.data(), x.n, t); y.p[(size_t) i] = { q.x, q.y, t }; } }      // a layer's own path has 16 points, at even times
            void change (const juce::MouseEvent& e)                                          // double-click: takes a point away, or puts one on the line
            {
                if (e.mods.isPopupMenu()) return; drawing = false; const int i = at (e.position), l = editing(), most = l < 0 ? (int) kFlightPts : (int) kFlightOwn; if (i >= 0) { if (count() > 2) edit ([i, l] (Flight& x) { auto cut = [i] (auto& p, int& n) { for (int k = i; k + 1 < n; ++k) p[(size_t) k] = p[(size_t) (k + 1)]; --n; p[0].t = 0; p[(size_t) (n - 1)].t = 1; }; if (l < 0) cut (x.p, x.n); else cut (x.layer[(size_t) l].p, x.layer[(size_t) l].n); }); over = -1; return; }
                if (count() < 2 || count() >= most) return; float best = 14, t = -1; for (int k = 1; k < 200; ++k) { const float u = (float) k / 200; const auto q = l < 0 ? flightPath (f().p.data(), f().n, u) : flightPath (f().layer[(size_t) l].p.data(), f().layer[(size_t) l].n, u); if (const float d = px (flown (q.x, q.y, l)).getDistanceFrom (e.position); d < best) { best = d; t = u; } } if (t < 0) return;
                edit ([t, l] (Flight& x) { auto add = [t] (auto& p, int& n) { const auto q = flightPath (p.data(), n, t); int k = n; while (k > 0 && p[(size_t) (k - 1)].t > t) { p[(size_t) k] = p[(size_t) (k - 1)]; --k; } p[(size_t) k] = { q.x, q.y, t }; ++n; }; if (l < 0) add (x.p, x.n); else add (x.layer[(size_t) l].p, x.layer[(size_t) l].n); });
            }
            void menu (const juce::MouseEvent& e)
            {
                juce::PopupMenu m; m.addSectionHeader ("Flight"); auto turn = [this] (float sx, float sy) { edit ([=] (Flight& x) { for (int i = 0; i < x.n; ++i) { x.p[(size_t) i].x *= sx; x.p[(size_t) i].y *= sy; } for (auto& y : x.layer) { for (int i = 0; i < y.n; ++i) { y.p[(size_t) i].x *= sx; y.p[(size_t) i].y *= sy; } if (sx * sy < 0) y.angle = -y.angle; } }); };
                m.addItem ("Mirror left and right", [turn] { turn (-1, 1); }); m.addItem ("Mirror front and behind", [turn] { turn (1, -1); }); m.addItem ("Even speed all the way", [this] { edit ([] (Flight& x) { if (x.n < 2) return; float len[kFlightPts] {}; for (int i = 1; i < x.n; ++i) { len[i] = len[i - 1]; for (int k = 0; k < 16; ++k) { const float a = x.p[(size_t) (i - 1)].t, w = (x.p[(size_t) i].t - a) / 16; const auto p = flightPath (x.p.data(), x.n, a + w * (float) k), q = flightPath (x.p.data(), x.n, a + w * (float) (k + 1)); len[i] += std::hypot (q.x - p.x, q.y - p.y); } } if (len[x.n - 1] > 0) for (int i = 0; i < x.n; ++i) x.p[(size_t) i].t = len[i] / len[x.n - 1]; }); }); m.addSeparator(); m.addItem ("Clear the path", [this] { edit ([] (Flight& x) { x.n = 0; x.on = false; }); });
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (e.eventComponent).withDeletionCheck (*e.eventComponent).withParentComponent (h.root).withMousePosition());
            }
        };
    }

    void flightTab (Panel& p)
    {
        Host& h = p.h; const Col k = tinted (kPageTint[4]), m = col (T().muted); auto F = [&h] () -> const Flight& { return h.st().flight; }; auto put = [&h] (auto f) { h.edit ([&] (State& s) { f (s.flight); }); }; auto S = std::make_shared<Sky> (h);
        p.lamp (17, 46, [F] { return F().on; }, [put] (bool o) { put ([o] (Flight& f) { f.on = o; }); }, k); auto& t = p.note (R (31, 35, 54, 21), "Flight", col (T().text)); t.f = plex (15, 2);
        auto going = [&h, F] { return h.sounding && F().loop && h.v.flight.progress >= 0; }; auto& pl = p.button (R (88, 35, 62, 21), "Play", [&h, S, going] { if (going()) h.p.playGesture (false); else S->play(); }); pl.enabled = [&h, F] { return h.p.gestureReady() && F().n > 0; }; pl.on = going; pl.icon = [going] (G& g, R r, Col c) { text (g, going() ? "Stop" : "Play", r, plex (12.5f, 1), c, Just::centred); }; pl.tip = "Flies it once, without a key.";
        auto& len = p.add<Field> (R (158, 35, 118, 21), Str ("Length"), [F] { return F().seconds; }, [put] (float v) { put ([v] (Flight& f) { f.seconds = v; }); }, 0.05f, 60.0f, true); len.fmt = [] (float v) { return Str (v, v < 10 ? 2 : 1) + " s"; };
        auto tog = [&] (R r, const char* s, bool Flight::* f, const char* tip) { auto& b = p.button (r, s, [put, f] { put ([f] (Flight& x) { x.*f = ! (x.*f); }); }); b.on = [F, f] { return F().*f; }; b.tip = tip; };
        tog (R (284, 35, 52, 21), "Loop", &Flight::loop, "Flies round and round while the note is held."); tog (R (342, 35, 82, 21), "Backwards", &Flight::reverse, "The same path from its end to its start."); tog (R (430, 35, 96, 21), "Keys start it", &Flight::keys, "Every new note starts the flight."); tog (R (532, 35, 112, 21), "Starts with host", &Flight::follow, "The host's transport starts it.");
        auto& nt = p.button (R (656, 35, 84, 21), "New take", [put, S] { const auto seed = (std::uint32_t) juce::Random::getSystemRandom().nextInt(); put ([seed] (Flight& f) { varyFlight (f, seed, 0.35f); }); if (hearIt) S->play(); }); nt.enabled = [F] { return F().n > 0; }; nt.tip = "A relative of this path. Undo brings the old one back.";
        auto& cl = p.button (R (746, 35, 90, 21), "Clear path", [put] { put ([] (Flight& f) { f.n = 0; f.on = false; for (auto& y : f.layer) y.n = 0; }); }); cl.enabled = nt.enabled;

        auto& d = lightBox (p.display (R (8, 64, 828, 498), {}), [S] { return S->key(); }, [S] (G& g, R r) { S->still (g, r); }, [S] (Light& L, R r) { S->strokes (L, r); }, [S] (G& g, R r) { S->words (g, r); }, 0.55f, 0.6f);
        d.grid = false; d.tip = "Draw one stroke. Drag a point to move it, double-click the line to add one. Shift draws over a path."; d.mouse = [S] (const juce::MouseEvent& e, int w) { S->press (e, w); };

        // the same flight over its time: how near it is, and the pitch it has
        const R time (8, 568, 828, 46); auto& tl = lightBox (p.display (time, {}), [S] { return S->facts.key; }, [S] (G& g, R r) { g.setColour (col (Scr().line, 0.7f)); g.fillRect (R (r.getX(), r.getCentreY(), r.getWidth(), 0.7f)); for (int i = 1; i < 4; ++i) { const float x = r.getX() + r.getWidth() * (float) i / 4; g.setColour (col (Scr().line, 0.7f)); g.fillRect (R (x, r.getY(), 0.8f, r.getHeight())); text (g, Str (S->facts.dur * (float) i / 4, 2) + " s", R (x + 4, r.getBottom() - 14, 60, 12), mono (9.5f), col (Scr().muted)); } },
        [S, F, &h] (Light& L, R r)
        {
            if (F().n < 1) return; const auto& x = S->facts; constexpr int N = Facts::N; std::array<P2, N + 1> a, b; const auto& V = h.v.flight; for (int i = 0; i <= N; ++i) { const float X = r.getX() + r.getWidth() * (float) i / N; a[(size_t) i] = { X, r.getBottom() - 3 - (r.getHeight() - 8) * 2.2f / (2.2f + x.far[(size_t) i]) }; b[(size_t) i] = { X, r.getCentreY() - (r.getHeight() / 2 - 4) * Facts::pitch (x.toward[(size_t) i]) / juce::jmax (0.5f, x.up, -x.down) }; }
            glow (L, a.data(), N + 1, near_(), r.getBottom(), 0.40f, 0.10f, 1.6f); L.poly (b.data(), N + 1, away().main, 0.34f, 1.3f); const float X = r.getX() + r.getWidth() * x.hitAt; L.streak (X, r.getY() + 2, r.getBottom() - 2, near_().hot, 0.7f, 0.7f, 1.6f);
            if (h.sounding && V.progress >= 0) { const float q = juce::jlimit (0.0f, 1.0f, V.progress * V.seconds / juce::jmax (0.05f, x.dur)); L.streak (r.getX() + r.getWidth() * q, r.getY(), r.getBottom(), away().hot, 0.5f, 0.5f, 1.5f); spark (L, a[(size_t) juce::roundToInt (q * N)], near_()); }
        }, [S, F] (G& g, R r) { if (F().n < 1) { text (g, "the flight over its time", r, plex (11.5f), col (Scr().muted), Just::centred); return; } text (g, "how near", R (r.getX() + 8, r.getY() + 4, 70, 13), plex (10.5f), col (Scr().accentText)); text (g, "pitch", R (r.getX() + 62, r.getY() + 4, 40, 13), plex (10.5f), col (Scr().trace)); });
        tl.grid = false; tl.tip = "Drag the bright line: the moment it passes you."; tl.mouse = [S, F, w0 = time.getWidth()] (const juce::MouseEvent& e, int w) { if (w > 1 || e.mods.isPopupMenu() || F().n < 2 || (w == 1 && e.getDistanceFromDragStart() < 3)) return; if (w == 1) S->setHit (juce::jlimit (0.02f, 0.98f, e.position.x / w0)); };

        // ready shapes
        const float x0 = 848; p.note (R (x0, 35, 100, 21), "Shapes", col (T().text), 12.5f, Just::centredLeft, 1); auto& he = p.button (R (x0 + 268, 35, 140, 21), "Hear it when drawn", [] { hearIt = ! hearIt; }); he.on = [] { return hearIt; }; he.tip = "A stroke, a shape or a new take plays at once.";
        for (int i = 0; i < 8; ++i)
        {
            Flight sh; shapeOf (i, sh); auto& b = p.button (R (x0 + 103.0f * (float) (i % 4), 60 + 51.0f * (float) (i / 4), 99, 47), kShape[i], [put, i, S] { put ([i] (Flight& f) { shapeOf (i, f); f.on = true; }); if (hearIt) S->play(); });
            b.tip = Str (kShape[i]) + ": takes the place of the path. Undo brings it back."; b.icon = [sh, i] (G& g, R r, Col ink)
            {
                const R q (r.getX() + 4, r.getY() + 4, r.getWidth() - 8, 25); g.setColour (col (T().inset)); g.fillPath (tile (q, 4)); float x1 = 1, y1 = 1, lowY = 0, topY = 0; std::array<FlightXY, 61> z; for (int j = 0; j <= 60; ++j) { z[(size_t) j] = flightPath (sh.p.data(), sh.n, (float) j / 60); x1 = juce::jmax (x1, std::abs (z[(size_t) j].x)); lowY = juce::jmin (lowY, z[(size_t) j].y); topY = juce::jmax (topY, z[(size_t) j].y); } y1 = juce::jmax (3.0f, topY - lowY);
                const float u = juce::jmin ((q.getWidth() / 2 - 8) / x1, (q.getHeight() - 8) / y1); const P2 c (q.getCentreX(), q.getCentreY() + (topY + lowY) / 2 * u); juce::Path w; for (int j = 0; j <= 60; ++j) { const P2 a (c.x + z[(size_t) j].x * u, c.y - z[(size_t) j].y * u); if (j == 0) w.startNewSubPath (a); else w.lineTo (a); } const juce::PathStrokeType thick (3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), thin (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); g.setColour (col (Scr().accent, 0.22f)); g.strokePath (w, thick); g.setColour (col (Scr().accentText)); g.strokePath (w, thin); const auto e = w.getCurrentPosition(); halo (g, e, 7, col (kPageTint[4]), 0.8f); g.setColour (col (Scr().text)); g.fillEllipse (R (3.4f, 3.4f).withCentre (e)); g.fillEllipse (R (3, 3).withCentre (c));
                text (g, kShape[i], r.withTrimmedTop (29).withTrimmedBottom (2), plex (11.5f, 1), ink, Just::centred);
            };
        }

        // what it is made of: one click makes one layer over. The one chosen under "One layer apart" or on Spirits when it flies, else the first that flies
        auto to = [&h] { return materials::target (h.st(), who > 0 ? who - 1 : h.layer, [&h] (int l) { return h.engineOf (l) < kEngines; }); }; auto flies = [&h, F] (int l) { return h.engineOf (l) < kEngines && ((F().layers >> l) & 1); };
        p.note (R (x0, 164, 90, 18), "Material", col (T().text), 12.5f, Just::centredLeft, 1); p.note (R (x0 + 90, 164, 318, 18), "", m, 11.5f, Just::centredRight).live = [&h, to, flies] { const int l = to(); return "a click makes layer " + h.nodeName (l) + " over" + (flies (l) ? "" : ", and it flies"); };
        for (int i = 0; i < materials::kCount; ++i)
        {
            const bool top = i < 5; const float w = top ? 78.4f : 99.0f, step = top ? 82.4f : 103.0f; auto& b = p.button (R (x0 + step * (float) (top ? i : i - 5), top ? 185.0f : 209.0f, w, 21), materials::kAll[i].name, [&h, put, S, F, to, flies, i]
            {
                const int l = to(); const bool started = ! flies (l); std::vector<std::pair<int, float>> dials; h.edit ([&] (State& s) { materials::put (i, l, s, [&dials] (int c, float v) { dials.push_back ({ c, v }); }); if (started) { s.flight.layers = (std::uint8_t) (s.flight.layers | (1 << l)); s.flight.on = true; } }); for (const auto& d : dials) h.change (d.first, d.second);
                h.look (l, h.tie); h.remake(); if (hearIt && F().n > 0) S->play(); const Str said = "Layer " + Str (l + 1) + " is now " + materials::kAll[i].name + ", " + h.layerName (l) + "." + (started ? " It flies." : "") + (F().n > 0 ? " Undo brings the old sound back." : " Draw a path or take a shape to hear it pass."); h.status = said;
                juce::Component::SafePointer<juce::Component> root (h.root); auto* hp = &h; juce::Timer::callAfterDelay (150, [root, hp, said] { if (root != nullptr) hp->status = said; });      // the page is built again under the mouse, which would say its tip
            });
            b.on = [&h, to, i] { const int l = to(); const auto& s = materials::sound (i); if (h.engineOf (l) != (int) s.soft[sEngine] || h.st().get (layerS (l, sOpt)) != s.soft[sOpt]) return false; for (int d = 0; d < kDials; ++d) if (std::abs (h.get (layerP (l, d)) - s.host[(size_t) d]) > 1.0e-3f) return false; return true; };
            b.tip = Str (materials::kAll[i].tip) + ". It takes the place of layer " + h.nodeName (to()) + "; nothing else changes.";
        }

        // who flies, and who is struck by the hit
        p.note (R (x0, 233, 120, 18), "Who flies", col (T().text), 12.5f, Just::centredLeft, 1); p.note (R (x0, 275, 160, 16), "Struck as it passes you", m, 11.5f);
#if CABAL_FX
        tog (R (x0 + 268, 230, 140, 20), "The track flies too", &Flight::input, "The track's input travels the shared path.");
#endif
        for (int l = 0; l < kLayers; ++l)
        {
            const float x = x0 + 51.4f * (float) l; auto have = [&h, l] { return h.engineOf (l) < kEngines; }; auto bits = [&] (float y, float hh, std::uint8_t Flight::* f, const Str& s, const Str& tip) { auto& b = p.button (R (x, y, 48, hh), s, [put, f, l] { put ([f, l] (Flight& q) { q.*f = (std::uint8_t) (q.*f ^ (1 << l)); }); }); b.on = [F, f, l] { return ((F().*f) >> l) & 1; }; b.fill = slotPage (l); b.enabled = have; b.tip = tip; };
            bits (252, 22, &Flight::layers, Str (l + 1), h.layerName (l) + " flies along."); bits (292, 20, &Flight::hitLayers, "Hit " + Str (l + 1), h.layerName (l) + " is struck in the nearest moment.");
        }
        juce::StringArray names { "One layer apart" }; for (int l = 0; l < kLayers; ++l) names.add (Str (l + 1) + " " + h.layerName (l)); p.menu (R (x0, 319, 200, 21), names, [] { return who; }, [&h] (int v) { who = v; h.remake(); }).tip = "A layer may start later, turned, farther out, or on a path of its own.";
        if (who > 0)
        {
            const int l = who - 1; auto Y = [F, l] () -> const FlightLayer& { return F().layer[(size_t) l]; }; auto own = [&] (float x, const char* s, float FlightLayer::* f, float lo, float hi, std::function<Str (float)> fmt, const char* unit) { auto& q = p.add<Field> (R (x, 343, 132, 20), Str (s), [Y, f] { return Y().*f; }, [put, f, l] (float v) { put ([f, l, v] (Flight& z) { z.layer[(size_t) l].*f = v; }); }, lo, hi, false); q.fmt = std::move (fmt); q.read = [unit] (const Str& z, float& v) { return readValue (z, unit, v); }; };
            own (x0, "Later", &FlightLayer::time, 0, 5, [] (float v) { return Str (v, 2) + " s"; }, "s"); own (x0 + 138, "Turned", &FlightLayer::angle, -180, 180, [] (float v) { return Str (juce::roundToInt (v)) + juce::String::fromUTF8 ("\xc2\xb0"); }, ""); own (x0 + 276, "Farther", &FlightLayer::distance, 0, 20, [] (float v) { return Str (v, 1) + " m"; }, "m");
            auto& o = p.button (R (x0 + 268, 319, 140, 21), "A path of its own", [put, l] { put ([l] (Flight& f) { auto& y = f.layer[(size_t) l]; if (y.n > 0) { y.n = 0; return; } if (f.n > 0) { const Flight c = f; Sky::ownFrom (y, c); } f.layers = (std::uint8_t) (f.layers | (1 << l)); }); }); o.on = [Y] { return Y().n > 0; }; o.enabled = [F] { return F().n > 0; }; o.tip = "Then drawing changes this layer's path only.";
        }
        else p.note (R (x0, 343, 408, 20), "Choose a layer to let it start later, turned, or on its own path.", m, 11.5f);

        // the dials
        auto dial = [&] (int i, const char* s, float Flight::* f, float lo, float hi, const char* u, int dec, float scale, const char* tip) { auto& q = p.add<Ring> (R (x0 + 136.0f * (float) (i % 3) + 18, 365 + 80.0f * (float) (i / 3), 100, 89), Str (s), [F, f, scale] { return (F().*f) * scale; }, [put, f, scale] (float v) { put ([f, v, scale] (Flight& z) { z.*f = v / scale; }); }, lo, hi, u, dec, (Flight().*f) * scale); q.rad = 21; q.tip = tip; return &q; };
        auto* sp = dial (0, "Speed", &Flight::speed, 0.25f, 4, "x", 2, 1, "Faster is shorter, and more Doppler."); sp->log = true; auto* di = dial (1, "Distance", &Flight::distance, 0.1f, 4, "x", 2, 1, "The whole path nearer or farther. Larger is also faster, so more Doppler."); di->log = true; for (auto* q : { sp, di }) q->fmt = [] (float v) { return "x " + Str (v, 2); };
        dial (2, "Size", &Flight::size, 0, 100, "%", 0, 100, "How big the thing is: a big one is wide as it passes."); dial (3, "Wildness", &Flight::wild, 0, 100, "%", 0, 100, "It does not fly quite straight."); dial (4, "Tone", &Flight::tone, -100, 100, "%", 0, 100, "Darker or brighter with the distance."); dial (5, "Hit", &Flight::hit, 0, 100, "%", 0, 100, "How hard the hit strikes the layers marked Hit.");
        auto fact = [&] (int i, const char* s, std::function<Str()> f) { const float x = x0 + 102.0f * (float) i; p.note (R (x, 533, 102, 16), "", col (T().text), 13, Just::centred, 1).live = std::move (f); p.note (R (x, 548, 102, 14), s, m, 11.5f, Just::centred); };
        fact (0, "nearest", [S, F] { return F().n < 1 ? Str ("-") : Str (S->facts.nearest, 1) + " m"; }); fact (1, "passes you at", [S, F] { return F().n < 1 ? Str ("-") : Str (S->facts.hitAt * S->facts.dur, 2) + " s"; }); fact (2, "fastest", [S, F] { return F().n < 1 ? Str ("-") : Str (juce::roundToInt (S->facts.fastest)) + " m/s"; }); fact (3, "Doppler, semitones", [S, F] { return F().n < 1 ? Str ("-") : show (S->facts.up, "", 1, true) + " / " + show (S->facts.down, "", 1, true); });

        // out: the flight as a file, as the render sheet makes it
        auto* w = &h.p.shop(); auto make = [&h, w, put, F] { if (F().n < 1) { h.status = "Draw a path first."; return; } if (! F().on) put ([] (Flight& f) { f.on = true; }); w->renderPass(); h.status = "Rendering the flight. It can be dragged out in a moment."; };
        auto& give = p.add<Tile> (R (x0 + 238, 568, 100, 46), Str ("Render it"), [&h, w, make] { if (! w->passIsNew()) { if (! w->pass.working) make(); return juce::StringArray(); } Str why; const auto f = writeFiles (w->pass.files, w->format.place(), w->format, nullptr, why); h.status = why; return f; });
        give.none = "Draw a path first."; give.ready = [F] { return F().n > 0; }; give.live = [w] { return Str (w->pass.working ? "Stop" : w->passIsNew() ? "Drag it out" : "Render it"); }; give.tip = "The flight as a file, for the timeline or a folder; a WAV has a marker at the hit. Format: menu, Render to a file.";
        give.go = [&h, w, make] { if (w->pass.working) w->stop (w->pass); else if (! w->passIsNew()) make(); else h.status = "Drag it to the timeline or a folder. A click on the waveform plays it."; };
        auto& sv = p.button (R (x0 + 344, 568, 64, 46), "Save", [&h, w] { auto* hp = &h; const auto at = w->format.place(); juce::Component::SafePointer<juce::Component> root (h.root); w->saveFiles (w->pass.files, at, w->format, [hp, root, at] (juce::StringArray f, Str why) { if (root != nullptr) hp->status = f.isEmpty() ? why : juce::File (f[0]).getFileName() + " is in " + at.getFullPathName() + "."; }); }); sv.enabled = [w] { return w->passIsNew(); }; sv.tip = "Writes it to the folder for renders.";
        auto look = [F, w] { return (F().n > 0 ? 1 : 0) + (w->pass.working ? 2 : 0) + (w->pass.files.empty() ? 0 : 4) + (w->passIsNew() ? 8 : 0); }; auto seen = std::make_shared<int> (-1); auto* tl2 = &give; auto pulled = std::make_shared<bool> (false);
        auto& wv = p.display (R (x0, 568, 232, 46), [F, w] (G& g, R r)
        {
            const auto& b = w->pass; auto say = [&] (const Str& t, Col c) { text (g, t, r, plex (11.5f), c, Just::centred); };
            if (b.working) { const float f = b.progress->load(); text (g, "Rendering, " + Str (juce::roundToInt (100 * f)) + " %", r.withTrimmedBottom (12), plex (11.5f), col (Scr().text2), Just::centred); const R q (r.getX() + 30, r.getBottom() - 14, r.getWidth() - 60, 3); g.setColour (col (Scr().line2)); g.fillRect (q); g.setColour (col (kPageTint[4])); g.fillRect (q.withWidth (q.getWidth() * f)); return; }
            if (F().n < 1) { say ("no path yet", col (Scr().muted)); return; } if (b.files.empty()) { say (b.note.isNotEmpty() ? b.note : Str ("the flight as a file: click to render"), col (Scr().text2)); return; }
            const auto& c = *b.files[0].clip; const bool ok = w->passIsNew(), on = w->isPlaying (&c); const R q = r.reduced (8, 7); drawClip (g, q, b.pics[0], col (ok ? Scr().trace : Scr().text2, ok ? 0.85f : 0.22f), on ? w->playAt() : -1); if (c.hit >= 0) { g.setColour (col (Scr().accent, ok ? 1.0f : 0.4f)); g.fillRect (R (q.getX() + q.getWidth() * (float) ((double) c.hit / (double) juce::jmax<size_t> (1, c.size())) - 0.7f, r.getY() + 3, 1.4f, r.getHeight() - 6)); }
            if (! ok) say ("changed since: click to render again", col (Scr().text)); else { const R t (r.getX() + 4, r.getY() + 3, 42, 12); g.setColour (col (T().inset, 0.85f)); g.fillPath (tile (t, 2)); text (g, Str (c.seconds(), 2) + " s", t, mono (9.5f), col (Scr().text2), Just::centred); }
        });
        wv.grid = false; wv.setMouseCursor (juce::MouseCursor::DraggingHandCursor); wv.tip = "The finished flight; the bright line is the hit. Click to hear it, drag it out to use it."; wv.liveWhen = [w, look, seen] { const int now = look(); const bool news = now != *seen; *seen = now; return news || w->pass.working || (! w->pass.files.empty() && w->isPlaying (w->pass.files[0].clip.get())); };
        wv.mouse = [w, make, tl2, pulled] (const juce::MouseEvent& e, int k2) { if (e.mods.isPopupMenu()) return; if (k2 == 0) *pulled = false; if (k2 == 1 && ! *pulled && e.getDistanceFromDragStart() > 5) { *pulled = true; tl2->drag(); tl2->going = false; } if (k2 != 2 || *pulled || w->pass.working) return; if (! w->passIsNew()) { make(); return; } const auto& c = w->pass.files[0].clip; if (w->isPlaying (c.get())) w->silence(); else w->play (c); };
    }
}
