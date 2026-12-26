// Cabal: MAIN, the first page (docs/cabal/onescreen). The whole sound on one screen: the eight layers over time with their toys, Epic and Bass,
// the chosen layer or effect with its toy and dials, the effects, the macros, the modulators to drag from, takes and delivery. Everything here moves controls and state the other pages also show.
#include "CabalPrefs.h"
#include "CabalEditor.h"
#include "CabalCompose.h"
#include "CabalSwell.h"
#include "CabalMarks.h"
#include "CabalToys.h"
#include "CabalSparks.h"

namespace cnc::ui
{
    //========================================================================== a toy, live
    bool LiveToy::update (Host& h, int l, int w, int hh)
    {
        const double now = Host::nowMs() * 0.001; const int e = h.engineOf (l); const float gain = h.sounding ? h.v.layerLevel[(size_t) l] : 0.0f;
        const float level = gain > 1.0e-4f ? juce::jlimit (0.0f, 1.0f, 1 + juce::Decibels::gainToDecibels (gain, -48.0f) / 48) : 0.0f;
        if (level > last + 0.12f) struck = now; last = level;
        if (img.isValid() && img.getWidth() == w && img.getHeight() == hh && level <= 0 && now - struck > 3 && ++skip < 4) return false; skip = 0;      // at rest it is drawn less often
        toys::Live v; v.time = now; v.level = level; v.hitAge = (float) juce::jmin (1.0e9, now - struck);
        for (int d = 0; d < 6; ++d) v.dial[d] = e < kEngines ? juce::jlimit (0.0f, 1.0f, normOf (control (layerP (l, d)), h.get (layerP (l, d)))) : 0.0f;
        v.option = e < kEngines ? h.geti (layerS (l, sOpt)) : 0;
        buf.assign ((size_t) (w * hh), 0u); toys::draw (e, v, kEngineTint[e < kEngines ? e : 0], buf.data(), w, hh); return take (w, hh);
    }
    bool LiveToy::updateFx (Host& h, int f, int w, int hh)
    {
        const double now = Host::nowMs() * 0.001; const bool on = h.on (fxOn (f)) && ! h.st().fxBypass; const float gain = h.sounding && on ? h.v.fxLevel[(size_t) f] : 0.0f;
        const float level = gain > 1.0e-4f ? juce::jlimit (0.0f, 1.0f, 1 + juce::Decibels::gainToDecibels (gain, -48.0f) / 48) : 0.0f;
        if (level > last + 0.12f) struck = now; last = level;
        if (img.isValid() && img.getWidth() == w && img.getHeight() == hh && level <= 0 && now - struck > 3 && ++skip < (on ? 4 : 30)) return false; skip = 0;
        toys::Live v; v.time = on ? now : 0.0; v.level = level; v.hitAge = (float) juce::jmin (1.0e9, now - struck);
        for (int d = 0; d < 6 && d < kFxDials[f]; ++d) v.dial[d] = juce::jlimit (0.0f, 1.0f, normOf (control (fxP (f, d)), h.get (fxP (f, d))));
        v.option = h.geti (fxS (f, vA)); buf.assign ((size_t) (w * hh), 0u); toys::drawFx (f, v, kFxTint[f], buf.data(), w, hh); return take (w, hh);
    }
    bool LiveToy::take (int w, int hh)      // the new picture into the image, only if it changed
    {
        const bool fresh = ! img.isValid() || img.getWidth() != w || img.getHeight() != hh; if (fresh) img = juce::Image (juce::Image::ARGB, w, hh, true, juce::SoftwareImageType());
        juce::Image::BitmapData px (img, juce::Image::BitmapData::readWrite); bool changed = fresh;
        for (int y = 0; y < hh; ++y) { auto* to = px.getLinePointer (y); const auto* from = buf.data() + (size_t) y * (size_t) w; if (changed || std::memcmp (to, from, (size_t) w * 4) != 0) { std::memcpy (to, from, (size_t) w * 4); changed = true; } }
        return changed;
    }

    namespace
    {
        constexpr float kPpu = 2.0f;                                          // pixels of a toy's picture per window pixel
        const Col kScreenInk = col (0xf0e9df), kScreenMuted = col (0xa29689);
        Str engineWord (Host& h, int l) { const int e = h.engineOf (l); return e < kEngines ? h.layerName (l) : Str ("Empty"); }
        bool used (Host& h, int l) { return h.engineOf (l) < kEngines; }

        // ---- one layer over time: where it starts and ends, and its envelope as the engine would make it
        struct Span { bool on = false, silent = false, oneShot = false; float start = 0, end = 0, key = 2; EnvSet e; std::vector<float> y; };
        float keySeconds (Host& h) { return juce::jlimit (0.05f, 60.0f, h.st().gesture.seconds); }
        Span spanOf (Host& h, int l)
        {
            Span s; if (! used (h, l)) return s; auto get = [&h] (int c) { return h.get (c); }; s.e = ampEnvSet (get, l, h.st(), h.p.tempo()); s.on = true; s.key = keySeconds (h); s.start = s.e.delay;
            const bool cut = h.st().gesture.on && h.st().gesture.exact && h.st().gesture.ends == 0;
            const float body = s.e.attack + s.e.hold + s.e.decay;
            if (s.start >= s.key) { s.silent = true; s.end = s.start + body; return s; }
            s.oneShot = s.e.sustain <= 0.001f && s.start + body <= s.key; s.end = s.oneShot ? s.start + body : s.key + s.e.release; if (cut) s.end = juce::jmin (s.end, s.key);
            return s;
        }
        void shape (Span& s, int points)
        {
            s.y.assign ((size_t) points, 0.0f); if (! s.on || s.silent || s.end <= s.start) return;
            constexpr double sr = 4000; cnc::Env env; env.prepare (sr); EnvSet e = s.e; e.delay = 0; e.loop = false; env.set (e); env.start (1.0f, false);
            const double len = s.end - s.start, release = s.oneShot ? 1.0e9 : (double) (s.key - s.start); double at = 0; bool off = false;
            for (int i = 0; i < points; ++i)
            {
                const double to = len * (double) (i + 1) / points; while (at < to) { double next = to; if (! off && release <= next) next = juce::jmax (at, release); const int n = (int) std::lround ((next - at) * sr); if (n > 0) env.advance (juce::jmin (n, 1000000)); at = next; if (! off && at >= release) { env.release(); off = true; } if (n <= 0 && next >= to) break; }
                at = to; s.y[(size_t) i] = juce::jlimit (0.0f, 1.0f, env.value());
            }
        }
        float hitSec (Host& h) { auto get = [&h] (int c) { return h.get (c); }; return (float) marks::hitSeconds (get, h.st(), h.p.tempo()); }
        Str roleOf (Host& h, int l)
        {
            if (! used (h, l)) return "empty"; auto get = [&h] (int c) { return h.get (c); }; const double bpm = h.p.tempo(); const int hitL = marks::hitLayer (get, h.st(), bpm); if (l == hitL) return "hit";
            const EnvSet e = ampEnvSet (get, l, h.st(), bpm); const float hit = (float) marks::hitSeconds (get, h.st(), bpm);
            if (e.delay < hit - 0.03f) return e.delay < 0.02f ? "lead-in" : "swing";
            if (e.attack < 0.02f && e.decay < 0.3f && e.sustain < 0.05f) return "crack";
            if (h.geti (layerP (l, lOct)) <= -1) return "low";
            if (e.delay > hit + 0.08f) return "debris";
            if (e.decay > 2.0f || e.release > 2.0f) return "tail";
            return "body";
        }

        //====================================================================== the timeline: one lane a layer, the lane's envelope along the time
        struct Screen : Ctl
        {
            explicit Screen (Host& x) : Ctl (x) { setTitle ("Timing"); setWantsKeyboardFocus (true); tip = "Drag a shape to move its start, its right end for its length. Drag HIT to move the hit and what follows."; }
            float extra = 0, range = 1, step = 0.1f; std::array<Span, kLayers> span; float hit = 0, swing = -1, settle = 0; juce::Image ground; std::uint64_t key = 0; float headAt = -1;
            int grab = -1, grabFlag = -1; bool stretch = false, moved = false; float start0 = 0, at0 = 0; std::array<float, kLayers> delay0 {}; std::array<bool, kLayers> moving {};
            static constexpr float x0 = 179, kTop = 24;
            float x1() const { return (float) getWidth() - 16; }
            float base (int = 0) const { return 189 + extra; } float tall() const { return 108 + extra * 0.55f; } float waveMid() const { return 80 + extra * 0.3f; }
            ClipPtr clip; std::vector<float> peak, low;
            void listen()      // the picture of everything: the loudest of each millisecond, and of the low end under it
            {
                const auto& w = h.p.shop().all; if (w.files.empty() || w.files[0].clip == clip) return; clip = w.files[0].clip; const auto& c = *clip; const int hop = juce::jmax (1, (int) (c.sr / 1000)); const size_t n = c.size() / (size_t) hop + 1; peak.assign (n, 0); low.assign (n, 0);
                const double k = 1 - std::exp (-6.2831853 * 110.0 / c.sr);
                for (const auto& ch : c.ch) { double a = 0, b = 0; for (size_t i = 0; i < ch.size(); ++i) { a += k * ((double) ch[i] - a); b += k * (a - b); auto& p = peak[i / (size_t) hop]; auto& q = low[i / (size_t) hop]; p = juce::jmax (p, std::abs (ch[i])); q = juce::jmax (q, (float) std::abs (b)); } }
                key = 0;
            }
            float yAt (int l, float x) const { const auto& q = span[(size_t) l]; const float a = xOf (q.start), b = xOf (q.end); if (q.y.empty() || x < a || x > b || b <= a) return base(); return base() - levelTall (l) * std::pow (q.y[(size_t) juce::jlimit (0, (int) q.y.size() - 1, (int) ((x - a) / (b - a) * (float) q.y.size()))], 0.55f); }
            float xOf (float t) const { return x0 + (x1() - x0) * t / juce::jmax (0.01f, range); } float tOf (float x) const { return (x - x0) * range / (x1() - x0); }
            int fps() const { return h.p.desk.unit == 1 ? 30 : h.p.desk.unit == 2 ? 60 : 0; }
            float levelTall (int l) const { return juce::jlimit (0.2f, 1.0f, 1 + h.get (layerP (l, lLevel)) / 30.0f) * tall(); }
            void gather()
            {
                hit = hitSec (h); float end = h.p.desk.lane > 0 ? juce::jmax (0.4f, h.st().gesture.seconds) : 0.4f; swing = -1;
                for (int l = 0; l < kLayers; ++l) { auto& s = span[(size_t) l]; s = spanOf (h, l); if (! s.on) continue; end = juce::jmax (end, s.silent ? s.start + 0.1f : s.end); if (s.start > 0.001f && s.start < hit - 0.002f && (swing < 0 || s.start < swing)) swing = s.start; }
                settle = h.st().settle;
                if (settle < 0) { auto get = [&h = h] (int c) { return h.get (c); }; const int l = marks::hitLayer (get, h.st(), h.p.tempo()); settle = l < 0 ? hit : hit + juce::jmin (span[(size_t) l].end - hit, span[(size_t) l].e.attack + span[(size_t) l].e.hold + span[(size_t) l].e.decay * 0.5f); }
                if (grab < 0 && grabFlag < 0)
                {
                    const float units = end * 1.02f * (float) (fps() > 0 ? fps() : 1); float st = 0;
                    if (fps() > 0) { for (float c : { 1.0f, 2.0f, 5.0f, 10.0f, 15.0f, 30.0f, 60.0f, 150.0f, 300.0f, 600.0f, 1800.0f }) { st = c; if (units / c <= 15) break; } } else { for (float c : { 0.05f, 0.1f, 0.2f, 0.25f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f, 20.0f, 60.0f }) { st = c; if (units / c <= 15) break; } }
                    step = st; range = st * std::ceil (units / st) / (float) (fps() > 0 ? fps() : 1);
                }
                for (auto& s : span) if (s.on) shape (s, juce::jlimit (8, 600, (int) (xOf (s.end) - xOf (s.start))));
            }
            std::uint64_t stamp()
            {
                std::uint64_t k = stir (stir (stir (T().bg, (float) getWidth()), (float) getHeight()), (float) h.p.desk.unit); k = stir (stir (k, keySeconds (h)), h.st().settle); k = stir (k, (float) h.layer); k = stir (stir (k, h.st().gesture.on ? 1.0f : 0.0f), h.st().gesture.exact ? 1.0f + (float) h.st().gesture.ends : 0.0f); k = stir (k, (float) h.p.tempo()); k = stir (k, range); k = stir (k, h.grain != nullptr ? (float) h.grain->mask : 0.0f); k = stir (k, igniting (h) ? 1.0f : 0.0f);
                for (int l = 0; l < kLayers; ++l) { k = stir (k, (float) h.engineOf (l)); if (! used (h, l)) continue; for (int c : { layerS (l, sDelay), layerS (l, sHold), layerS (l, sCurve), layerS (l, sAmpSync), layerS (l, sFromDelay), layerP (l, lA), layerP (l, lD), layerP (l, lS), layerP (l, lR), layerP (l, lLevel), layerP (l, lMute), layerP (l, lSolo), layerP (l, lOct) }) k = stir (k, h.get (c)); }
                return k;
            }
            void tick() override
            {
                listen(); gather(); if (h.grain == nullptr) h.grain = std::make_shared<Grain>(); auto& gr = *h.grain;
                if (gr.mask != 0 && (gr.part() >= 1 || ! sparksOn())) gr.mask = 0;
                const auto k = stamp(); if (k != key) { key = k; ground = {}; for (int l = 0; l < kLayers; ++l) gr.to[(size_t) l] = lineOf (l); gr.last = gr.to; repaint(); }
                if (gr.mask != 0) repaint();
                if (igniting (h)) { repaint(); for (int l = 0; l < kLayers; ++l) if (const float u = lit (h, l, 0.05, 0.08, 0.65); u > 0 && u < 1 && ! gr.to[(size_t) l].empty()) embers.emit (gr.to[(size_t) l][(size_t) (u * (float) (Grain::N - 1))], slotPage (l), 6); }
                burn();
                const float at = h.p.gestureRunning() ? h.p.gestureProgress() : -1.0f; const float now = at < 0 ? -1.0f : xOf (at * keySeconds (h));
                if (std::abs (now - headAt) > 0.4f) { for (float x : { headAt, now }) if (x >= 0) repaint ((int) x - 3, (int) kTop - 6, 7, (int) base() - (int) kTop + 14); headAt = now; }
            }
            // a lane's shape as points, for the grain
            Grain::Line lineOf (int l) const
            {
                const auto& s = span[(size_t) l]; if (! s.on || s.silent || s.y.empty()) return {}; const float a = xOf (s.start), b = xOf (s.end), yB = base (l), tallest = levelTall (l);
                Grain::Line p { { a, yB } }; for (int i = 0; i < (int) s.y.size(); ++i) p.push_back ({ a + (b - a) * (float) (i + 1) / (float) s.y.size(), yB - tallest * std::pow (s.y[(size_t) i], 0.55f) });
                return Grain::even (p);
            }
            // a loaded preset: each lane draws itself from its start with a bright tip, then flashes once
            void drawLighting (G& g) const
            {
                for (int l = 0; l < kLayers; ++l)
                {
                    const auto& p = h.grain->to[(size_t) l]; const float u = lit (h, l, 0.05, 0.08, 0.65); if (p.empty() || u <= 0) continue; const int n = (int) (u * (float) (p.size() - 1)); const Col k = slotPage (l);
                    juce::Path line; line.startNewSubPath (p[0]); for (int i = 1; i <= n; ++i) line.lineTo (p[(size_t) i]);
                    const float flash = u < 1 ? 0.0f : 1.0f - lit (h, l, 0.7, 0.08, 0.5);
                    if (flash > 0) { g.setColour (k.withAlpha (0.35f * flash)); g.strokePath (line, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
                    g.setColour (k.interpolatedWith (col (T().value), 0.6f * flash)); g.strokePath (line, juce::PathStrokeType (l == h.layer ? 2.0f : 1.4f, juce::PathStrokeType::curved));
                    if (u < 1) { const P2 tip = p[(size_t) n]; g.setColour (k.withAlpha (0.35f)); g.fillEllipse (R (18, 18).withCentre (tip)); g.setColour (col (0xfdf8f2u)); g.fillEllipse (R (6, 6).withCentre (tip)); }
                }
            }
            // embers where the sound is now on each lane: more of them where the layer is louder, so a tail thins as it dies
            Embers embers; double started = -1.0e9; int voices = 0;
            void burn()
            {
                const double now = sparkNow();
                if (h.p.gestureRunning()) started = now - (double) (h.p.gestureProgress() * keySeconds (h)); else if (h.v.voices > voices) started = now;      // Play, or a note from the track
                voices = h.sounding ? h.v.voices : 0; const float t = (float) (now - started);
                if (sparksOn() && h.sounding && t >= 0 && t < range) for (int l = 0; l < kLayers; ++l)
                {
                    const auto& s = span[(size_t) l]; if (! s.on || s.silent || s.y.empty() || h.v.layerLevel[(size_t) l] < 2.0e-4f || t < s.start || t > s.end) continue;
                    const size_t i = juce::jmin (s.y.size() - 1, (size_t) ((t - s.start) / juce::jmax (0.001f, s.end - s.start) * (float) s.y.size())); const float loud = std::pow (s.y[i], 0.55f);
                    for (int n = (int) (loud * (h.slow ? 1.2f : 2.6f) + embers.r.nextFloat()); --n >= 0;) embers.emit ({ xOf (t), base (l) - levelTall (l) * loud }, slotPage (l), 7);
                }
                if (const auto area = embers.step(); ! area.isEmpty()) repaint (area);
            }
            void still (G& g)
            {
                const auto r = getLocalBounds().toFloat(); face (g, r.reduced (0.5f), Face::plate, 12, col (T().panel));
                const int f = fps(); const Col muted = col (T().muted), ink = col (T().text); const float yB = base();
                text (g, "Timing", R (15, 10, 120, 22), fell (19), ink);
                text (g, f > 0 ? "hit: frame " + Str (juce::roundToInt (hit * (float) f)) + ", " + Str (hit, 2) + " s" : "hit: " + Str (hit, 2) + " s", R (15, 60, 160, 18), mono (11), col (T().accentText));
                text (g, "Everything", R (15, 80, 150, 20), fell (16), ink); text (g, "with the low end under it", R (15, 99, 160, 14), plex (10.5f), muted);
                for (int i = 0; ; ++i) { const float u = step * (float) i, t = u / (float) (f > 0 ? f : 1); if (t > range * 1.0001f || i > 80) break; const float x = xOf (t); g.setColour (col (T().line2, 0.30f)); g.fillRect (R (x, kTop, 1, yB - kTop)); text (g, f > 0 ? Str (juce::roundToInt (u)) : Str (u, step < 1 ? 2 : 0), R (x + 3, 22, 40, 13), mono (9.5f), muted); }
                if (! peak.empty() && clip != nullptr)
                {
                    float top = 1.0e-4f; for (float v : peak) top = juce::jmax (top, v); const float mid = waveMid(), amp = 29 + extra * 0.12f;
                    auto most = [] (const std::vector<float>& v, float a, float b) { float m = 0; for (int k = juce::jmax (0, (int) (a * 1000)), z = juce::jmin ((int) v.size(), (int) (b * 1000) + 1); k < z; ++k) m = juce::jmax (m, v[(size_t) k]); return m; };
                    for (float x = x0; x < x1(); x += 4) { const float a = tOf (x), b = tOf (x + 4), pk = std::sqrt (most (peak, a, b) / top), q = std::sqrt (most (low, a, b) / top); if (pk <= 0.004f) continue; g.setColour (ink.withAlpha (0.16f)); g.fillRect (R (x, mid - amp * pk, 2, 2 * amp * pk)); if (q > 0.01f) { g.setColour (ink.withAlpha (0.30f)); g.fillRect (R (x, mid - amp * q * 0.8f, 2, 2 * amp * q * 0.8f)); } }
                }
                auto get = [&h = h] (int c) { return h.get (c); }; const bool quiet = (h.grain != nullptr && h.grain->mask != 0) || igniting (h);
                std::vector<int> order; for (int l = 0; l < kLayers; ++l) if (l != h.layer && span[(size_t) l].on) order.push_back (l); if (span[(size_t) h.layer].on) order.push_back (h.layer);      // the chosen one on top
                int bar = 0; std::vector<R> tags;
                for (int l = 0; l < kLayers; ++l) { const auto& q = span[(size_t) l]; if (! q.on) continue; g.setColour (slotPage (l, marks::heard (get, l) && ! q.silent ? (l == h.layer ? 1.0f : 0.6f) : 0.2f)); g.fillRoundedRectangle (R (xOf (q.start), yB + 4 + 2.8f * (float) bar++, juce::jmax (4.0f, xOf (q.end) - xOf (q.start)), 1.9f), 1); }
                for (int l : order)
                {
                    const auto& q = span[(size_t) l]; if (quiet || q.silent || q.y.empty()) continue; const bool sel = l == h.layer; const float a = xOf (q.start), b = xOf (q.end), top_ = levelTall (l); const Col k = slotPage (l, marks::heard (get, l) ? 1.0f : 0.35f);
                    juce::Path line; line.startNewSubPath (a, yB); for (int i = 0; i < (int) q.y.size(); ++i) line.lineTo (a + (b - a) * (float) (i + 1) / (float) q.y.size(), yB - top_ * std::pow (q.y[(size_t) i], 0.55f));
                    juce::Path fill = line; fill.lineTo (b, yB); fill.closeSubPath(); g.setGradientFill (juce::ColourGradient (k.withMultipliedAlpha (sel ? 0.55f : 0.22f), 0, yB - top_, k.withMultipliedAlpha (sel ? 0.12f : 0.03f), 0, yB, false)); g.fillPath (fill);
                    g.setColour (k.withMultipliedAlpha (sel ? 1.0f : 0.8f)); g.strokePath (line, juce::PathStrokeType (sel ? 2.2f : 1.3f, juce::PathStrokeType::curved));
                }
                for (int l = 0; l < kLayers; ++l)
                {
                    const auto& q = span[(size_t) l]; if (! q.on) continue;
                    if (q.silent || q.y.empty()) { if (q.silent) text (g, Str (l + 1) + " starts after the end", R (juce::jlimit (x0, x1() - 140, xOf (q.start)) + 4, yB - 16, 140, 13), plex (10), slotPage (l, 0.8f)); continue; }
                    const Str n = Str (l + 1) + " " + engineWord (h, l); const auto f2 = fell (13.5f); const float w = wide (n, f2) + 10;
                    size_t top = 0; for (size_t i = 1; i < q.y.size(); ++i) if (q.y[i] > q.y[top] + 1.0e-4f) top = i; const float px = xOf (q.start) + (xOf (q.end) - xOf (q.start)) * (float) top / (float) q.y.size(), py = yB - levelTall (l) * std::pow (q.y[top], 0.55f);
                    R box (juce::jlimit (x0, x1() - w, px + 6), juce::jlimit (36.0f, yB - 20, py - 17), w, 16);
                    for (int go = 0; go < 14; ++go) { bool over = false; for (const auto& o : tags) if (o.intersects (box)) { box.setY (o.getBottom() + 1); over = true; } if (! over) break; } tags.push_back (box);
                    g.setColour (col (T().panel, 0.86f)); g.fillRoundedRectangle (box, 5); text (g, n, box, f2, slotPage (l, l == h.layer ? 1.0f : 0.75f), Just::centred);
                }
                // flags: the hit's line in ember, the others small beside it
                const float fx[4] = { x0, swing >= 0 ? xOf (swing) : -1, xOf (hit), xOf (settle) }; const char* const fn[4] = { "START", "SWING", "HIT", "SETTLE" };
                const auto at = flags();
                for (int i = 0; i < 4; ++i)
                {
                    if (fx[i] < 0) continue; const R q = at[(size_t) i]; if (i == 2) { g.setColour (col (T().accent, 0.85f)); g.fillRect (R (fx[i] - 0.7f, 18, 1.5f, yB + 26 - 18)); }
                    g.setColour (i == 2 ? col (T().accent, 0.9f) : col (T().tabClosed)); g.fillRoundedRectangle (q, 5); if (i != 2) { g.setColour (col (T().line2)); g.drawRoundedRectangle (q, 5, 0.8f); }
                    text (g, fn[i], q.translated (0, 0.2f), mono (8.5f), col (i == 2 ? 0xfffaf2u : T().muted), Just::centred);
                }
            }
            // START, SWING, HIT, SETTLE: the hit's flag stands on its line, the others give way to it and to each other
            std::array<R, 4> flags() const
            {
                std::array<R, 4> q; const auto box = [] (float x) { return R (x, 7, 42, 12); };
                q[2] = box (juce::jlimit (x0 - 18, x1() - 42, xOf (hit) - 18));
                q[0] = box (juce::jmin (x0, q[2].getX() - 45));
                q[1] = swing >= 0 ? box (juce::jlimit (q[0].getRight() + 3, juce::jmax (q[0].getRight() + 3, q[2].getX() - 45), xOf (swing))) : R();
                q[3] = box (juce::jlimit (q[2].getRight() + 3, x1() - 42, xOf (settle)));
                return q;
            }
            void paint (G& g) override
            {
                const float z = juce::jlimit (1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
                if (ground.isNull() || ground.getWidth() != juce::roundToInt ((float) getWidth() * z) || textHook != nullptr) { ground = juce::Image (juce::Image::ARGB, juce::roundToInt ((float) getWidth() * z), juce::roundToInt ((float) getHeight() * z), true); G q (ground); q.addTransform (juce::AffineTransform::scale (z)); still (q); }
                g.drawImageTransformed (ground, juce::AffineTransform::scale (1 / z));
                if (h.grain != nullptr && h.grain->mask != 0) h.grain->draw (g);
                else if (h.grain != nullptr && igniting (h)) drawLighting (g);
                embers.draw (g);
                if (headAt >= 0) { g.setColour (col (T().value, 0.85f)); g.fillRect (R (headAt - 0.6f, kTop, 1.4f, base() - kTop)); }
                if (key_ && hasKeyboardFocus (false)) ring (g, getLocalBounds().toFloat(), 12);
            }
            bool key_ = false;

            // ---- the mouse
            int flagAt (P2 p) const
            {
                if (std::abs (p.x - xOf (hit)) < 4 && p.y < base() && p.y > 2) return 2;      // the hit's line can be grabbed anywhere
                if (p.y > 23) return -1; const auto q = flags();
                if (q[2].expanded (5, 6).contains (p)) return 2; if (swing >= 0 && q[1].expanded (2, 6).contains (p)) return 1; if (q[3].expanded (2, 6).contains (p)) return 3; return -1;
            }
            int shapeAt (P2 p, bool& end) const
            {
                end = false; if (p.y < 26 || p.y > base() + 30 || p.x < x0 - 8) return -1;
                std::vector<int> order; if (span[(size_t) h.layer].on) order.push_back (h.layer); for (int l = kLayers; --l >= 0;) if (l != h.layer && span[(size_t) l].on) order.push_back (l);
                for (int l : order) { const auto& q = span[(size_t) l]; if (q.silent) continue; if (std::abs (p.x - xOf (q.end)) < 7 && p.y > base() - levelTall (l) - 6) { end = true; return l; } }
                int best = -1; float bestH = 1.0e9f;      // the lowest shape under the mouse: the small ones stay reachable inside the big ones
                for (int l : order) { const auto& q = span[(size_t) l]; if (p.x < xOf (q.start) - 3 || p.x > xOf (q.end)) continue; const float y = yAt (l, juce::jmax (p.x, xOf (q.start) + 1)); if (p.y >= y - 5 && base() - y < bestH) { bestH = base() - y; best = l; } }
                if (best < 0) for (int l : order) if (span[(size_t) l].silent && p.y > base() - 20 && p.x >= xOf (span[(size_t) l].start) - 3) return l;
                return best;
            }
            void mouseMove (const juce::MouseEvent& e) override
            {
                bool end = false; const int f = flagAt (e.position), l = f >= 0 ? -1 : shapeAt (e.position, end);
                setMouseCursor (f >= 1 || end ? juce::MouseCursor::LeftRightResizeCursor : l >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
            }
            float snapped (float t, const juce::MouseEvent& e) const { if (e.mods.isShiftDown()) return t; const float g = fps() > 0 ? 1.0f / (float) fps() : 0.01f; return std::round (t / g) * g; }
            float delayValue (int l, float seconds) const { return juce::jlimit (0.0f, control (layerS (l, sDelay)).hi, h.on (layerS (l, sAmpSync)) ? (float) (seconds * h.p.tempo() / 60.0) : seconds); }
            void mouseDown (const juce::MouseEvent& e) override
            {
                key_ = false; grab = grabFlag = -1; moved = false; if (e.mods.isPopupMenu()) { bool end = false; const int l = shapeAt (e.position, end); if (l >= 0) layerMenu (l); return; }
                gather(); const int f = flagAt (e.position);
                if (f >= 1) { grabFlag = f; at0 = f == 1 ? swing : f == 2 ? hit : settle; for (int l = 0; l < kLayers; ++l) { const auto& s = span[(size_t) l]; delay0[(size_t) l] = s.start; moving[(size_t) l] = s.on && (f == 2 ? s.start >= hit - 0.002f : f == 1 && s.start >= swing - 0.002f && s.start < hit - 0.002f); } return; }
                const int l = shapeAt (e.position, stretch); if (l < 0) return; grab = l; start0 = span[(size_t) l].start; at0 = stretch ? span[(size_t) l].end : start0; if (l != h.layer || h.focusFx >= 0) h.look (l, h.tie);
            }
            void start (int c) { h.p.begin (c); }
            void mouseDrag (const juce::MouseEvent& e) override
            {
                if (e.mods.isPopupMenu() || (grab < 0 && grabFlag < 0) || (! moved && e.getDistanceFromDragStart() < 3)) return;
                const float dt = tOf (e.position.x) - tOf (e.mouseDownPosition.x);
                if (grabFlag == 3) { const float t = juce::jlimit (hit, range, snapped (at0 + dt, e)); h.edit ([t] (State& s) { s.settle = t; }); moved = true; h.status = "Settle at " + Str (t, 2) + " s."; tick(); return; }
                if (grabFlag >= 1)
                {
                    const float to = juce::jlimit (0.0f, 9.9f, snapped (at0 + dt, e)), by = to - at0;
                    for (int l = 0; l < kLayers; ++l) if (moving[(size_t) l]) { const int c = layerS (l, sDelay), on = layerS (l, sFromDelay); if (! moved) { start (c); if (! h.on (on)) h.change (on, 1); } h.p.setValue (c, delayValue (l, juce::jmax (0.0f, delay0[(size_t) l] + by))); }
                    moved = true; h.status = (grabFlag == 2 ? "Hit at " : "Swing at ") + Str (to, 2) + " s" + (fps() > 0 ? ", frame " + Str (juce::roundToInt (to * (float) fps())) : Str()) + "."; tick(); return;
                }
                const int l = grab;
                if (! stretch)
                {
                    const float to = juce::jmax (0.0f, snapped (start0 + dt, e)); const int c = layerS (l, sDelay); if (! moved) { start (c); if (! h.on (layerS (l, sFromDelay))) h.change (layerS (l, sFromDelay), 1); }
                    h.p.setValue (c, delayValue (l, to)); moved = true; h.status = h.nodeName (l) + " starts at " + Str (to, 2) + " s" + (fps() > 0 ? ", frame " + Str (juce::roundToInt (to * (float) fps())) : Str()) + "."; tick(); return;
                }
                const auto& s = span[(size_t) l]; const float to = juce::jmax (start0 + 0.01f, snapped (at0 + dt, e)), L = keySeconds (h);
                if (! moved) { for (int c : { layerP (l, lD), layerP (l, lS), layerP (l, lR) }) start (c); }
                if (to <= L) { h.p.setValue (layerP (l, lS), 0); h.p.setValue (layerP (l, lD), juce::jlimit (control (layerP (l, lD)).lo, control (layerP (l, lD)).hi, to - start0 - s.e.attack - s.e.hold)); }
                else { if (s.e.sustain <= 0.001f) h.p.setValue (layerP (l, lS), control (layerP (l, lS)).hi * 0.35f); h.p.setValue (layerP (l, lR), juce::jlimit (control (layerP (l, lR)).lo, control (layerP (l, lR)).hi, to - L)); }
                moved = true; h.status = h.nodeName (l) + " lasts " + Str (to - start0, 2) + " s."; tick();
            }
            void mouseUp (const juce::MouseEvent&) override
            {
                if (moved) { if (grabFlag == 1 || grabFlag == 2) { for (int l = 0; l < kLayers; ++l) if (moving[(size_t) l]) h.p.end (layerS (l, sDelay)); } else if (grab >= 0) { if (stretch) for (int c : { layerP (grab, lD), layerP (grab, lS), layerP (grab, lR) }) h.p.end (c); else h.p.end (layerS (grab, sDelay)); } }
                if (moved && ! h.st().gesture.on && grabFlag != 3) { float last = 0; for (int l = 0; l < kLayers; ++l) if (used (h, l)) last = juce::jmax (last, spanOf (h, l).start); if (last + 0.05f >= keySeconds (h)) h.edit ([last] (State& s) { s.gesture.seconds = juce::jmin (60.0f, last + 0.5f); s.gesture.exact = false; }); }      // a plain sound is held long enough for every layer to be heard
                grab = grabFlag = -1; moved = false; key = 0; tick();
            }
            void layerMenu (int l)
            {
                juce::PopupMenu m; juce::Component::SafePointer<Screen> s (this); m.addSectionHeader (h.nodeName (l));
                m.addItem ("Change the engine...", [s, l] { if (s) openEnginePicker (s->h, *s, l); });
                m.addItem ("Start at 0", [s, l] { if (s) s->h.change (layerS (l, sDelay), 0); });
                m.addItem ("Start at the hit", [s, l] { if (s) { s->h.change (layerS (l, sFromDelay), 1); s->h.change (layerS (l, sDelay), s->delayValue (l, hitSec (s->h))); } });
                m.addItem ("Every dial: Spirits", [s, l] { if (s) { s->h.look (l, s->h.tie); s->h.goTo (0); } });
                m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (h.root).withMousePosition());
            }
            bool keyPressed (const juce::KeyPress& k) override
            {
                const float d = k.isKeyCode (juce::KeyPress::rightKey) ? 1.0f : k.isKeyCode (juce::KeyPress::leftKey) ? -1.0f : 0.0f;
                if (d == 0 || ! used (h, h.layer)) return false; key_ = true; const int c = layerS (h.layer, sDelay); h.change (layerS (h.layer, sFromDelay), 1); h.change (c, delayValue (h.layer, juce::jmax (0.0f, spanOf (h, h.layer).start + d * (fps() > 0 ? 1.0f / (float) fps() : 0.01f)))); tick(); return true;
            }
        };

        //====================================================================== the head of a lane: the toy, the name, what the layer does, its level
        struct LayerTile : Ctl
        {
            LayerTile (Host& x, int layer) : Ctl (x), l (layer) { setWantsKeyboardFocus (true); setTitle ("Layer " + Str (layer + 1)); tip = "Click to choose this layer. Double-click to change its engine."; }
            int l; LiveToy toy; std::uint64_t seen = 0;
            R toyBox() const { return { 3, 3, 56, (float) getHeight() - 6 }; }
            R mBox() const { return { 100, (float) getHeight() - 22, 19, 18 }; } R sBox() const { return mBox().translated (22, 0); } R tieBox() const { return { 116, 22, 28, 15 }; }
            int tieInto (int& from) const { from = -1; for (int t = 0; t < kTies; ++t) if (const auto& x = h.st().tie[(size_t) t]; x.used() && x.to == l && ! Host::isInput (x.from)) { from = x.from; return t; } return -1; }
            void tick() override
            {
                const bool toyMoved = toy.update (h, l, juce::roundToInt (toyBox().getWidth() * kPpu), juce::roundToInt (toyBox().getHeight() * kPpu));
                int from; const int t = tieInto (from);
                std::uint64_t k = stir (stir (stir (T().bg, (float) h.engineOf (l)), h.get (layerP (l, lLevel))), h.get (layerP (l, lMute))); k = stir (stir (stir (stir (k, h.get (layerP (l, lSolo))), h.layer == l ? 1.0f : 0.0f), (float) t), (float) from); k ^= (std::uint64_t) roleOf (h, l).hashCode64();
                if (k != seen) { seen = k; repaint(); } else if (toyMoved) repaint (toyBox().toNearestInt());
            }
            void paint (G& g) override
            {
                const auto r = getLocalBounds().toFloat(); const bool sel = h.layer == l, on = used (h, l);
                g.setColour (col (T().inset)); g.fillRoundedRectangle (r.reduced (1), 9); g.setColour (sel ? slotPage (l) : col (T().line2, 0.8f)); g.drawRoundedRectangle (r.reduced (1), 9, sel ? 1.8f : 1.0f);
                toy.draw (g, toyBox());
                const float x = 62, W = r.getWidth() - x - 4; const Str n = Str (l + 1) + " " + engineWord (h, l); text (g, n, R (x, 4, W, 18), named (n, W, 14.5f), col (on ? Scr().text : Scr().muted));      // the tile is a display
                if (on)
                {
                    int from; const int t = tieInto (from);
                    text (g, roleOf (h, l), R (x, 22, t >= 0 ? 52.0f : W, 14), fell (12.5f), slotCol (l)); text (g, Str (juce::roundToInt (h.get (layerP (l, lLevel)))) + " dB", R (x, 41, 38, 15), mono (10), col (Scr().text));
                    for (int i = 0; i < 2; ++i) { const R q = i == 0 ? mBox() : sBox(); const bool o = h.on (layerP (l, i == 0 ? lMute : lSolo)); const Col c = i == 0 ? col (T().text) : col (T().solo); g.setColour (o ? c : col (T().panel)); g.fillRect (q); g.setColour (col (o ? T().text : T().line2, o ? 0.0f : 1.0f)); g.drawRect (q, 1.0f); text (g, i == 0 ? "M" : "S", q, fell (13), o ? inkOn (c) : col (hot ? T().text : T().muted), Just::centred); }
                    if (t >= 0) { const R q = tieBox(); g.setColour (slotPage (from, 0.28f)); g.fillRoundedRectangle (q, 6); tieIcon (g, h.st().tie[(size_t) t].kind, R (q.getX() + 4, q.getY() + 2.5f, 10, 10), col (Scr().text)); text (g, Str (from + 1), R (q.getX() + 15, q.getY(), 11, q.getHeight()), mono (10), col (Scr().text), Just::centred); }
                }
                else text (g, "+ engine", R (x, 27, W, 15), plex (11), col (Scr().muted));
                ring (g, r, 9);
            }
            void mouseUp (const juce::MouseEvent& e) override
            {
                if (e.mods.isPopupMenu() || ! getLocalBounds().contains (e.getPosition())) return; const auto p = e.position;
                if (used (h, l) && (mBox().expanded (1).contains (p) || sBox().expanded (1).contains (p))) { const int c = layerP (l, mBox().expanded (1).contains (p) ? lMute : lSolo); h.change (c, h.on (c) ? 0.0f : 1.0f); h.remake(); return; }
                int from; if (const int t = tieInto (from); t >= 0 && tieBox().contains (p)) { h.look (l, t); h.goTo (1); return; }
                h.look (l, h.tie); if (! used (h, l)) openEnginePicker (h, *this, l);
            }
            void mouseDoubleClick (const juce::MouseEvent& e) override { if (e.x < 60) openEnginePicker (h, *this, l); }
            bool keyPressed (const juce::KeyPress& k) override { if (! k.isKeyCode (juce::KeyPress::returnKey)) return false; h.look (l, h.tie); return true; }
        };

        //====================================================================== the picture of the sound: its spectrum over time, the start in front
        inline const std::uint32_t kCardTint[8] = { 0x4cc4a8, 0xb98be0, 0xe2c04e, 0xe8682e, 0x8ea4ff, 0xe86f9a, 0x5ea2e8, 0x8fd06a };      // the drawers' frames

        struct Drawer : Ctl      // the ground of a pop-up over the page: its frame in its colour, its name, what a click does not fall through
        {
            Drawer (Host& x, const Str& n, int tint_) : Ctl (x), name (n), tint (tint_) { setTitle (n); } Str name; int tint;
            std::function<void (juce::Point<int>)> dragged; juce::Point<int> was; bool moving = false;      // by its title, out of the way of what it covers
            void mouseMove (const juce::MouseEvent& e) override { setMouseCursor (dragged && e.y < 38 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor); }
            void mouseDown (const juce::MouseEvent& e) override { moving = dragged && e.y < 38; was = e.getScreenPosition(); }
            void mouseDrag (const juce::MouseEvent& e) override { if (! moving) return; const float scale = juce::Component::getApproximateScaleFactorForComponent (this); const auto now = e.getScreenPosition(); const juce::Point<int> by (juce::roundToInt ((float) (now.x - was.x) / scale), juce::roundToInt ((float) (now.y - was.y) / scale)); if (by.isOrigin()) return; was = now; dragged (by); }
            void paint (G& g) override
            {
                const auto r = getLocalBounds().toFloat().reduced (1); const Col k = tinted (kCardTint[tint]);
                g.setColour (col (T().panel).darker (0.04f)); g.fillRoundedRectangle (r, 14); g.setColour (k.withAlpha (0.85f)); g.drawRoundedRectangle (r, 14, 1.3f);
                if (name.isNotEmpty()) { g.setColour (col (T().line2)); for (int i = 0; i < 2; ++i) for (int k = 0; k < 6; ++k) g.fillEllipse (r.getCentreX() - 15 + (float) k * 6, 6 + (float) i * 5, 1.8f, 1.8f); text (g, name, R (16, 9, 200, 24), fell (19), col (T().text)); g.setColour (col (T().line2, 0.7f)); g.fillRect (R (14, 38, r.getWidth() - 26, 1)); }
            }
        };

        //====================================================================== dials and sliders
        struct Dial : ValueCtl      // a soft knob with its number in it; its word under it
        {
            using ValueCtl::ValueCtl; float rad = 21, numSize = 11.5f, nameSize = 13, lift = 0; bool named_ = true; std::function<Str (float)> num; Comet trail;
            // heat (Epic and Bass): the arc burns from deep to pale as it rises, and throws sparks while it moves or the sound plays
            int heated = 0; Embers embers; float hotN = -1; double hotAt = -1.0e9;      // 1 red to gold, 2 blue to ice
            static constexpr float kArc0 = -2.3562f, kArc = 4.7124f;
            void tick() override
            {
                ValueCtl::tick(); if (trail.push (norm())) repaint(); if (heated == 0) return;
                const float n = norm(); const double t = sparkNow(); if (hotN >= 0 && std::abs (n - hotN) > 0.001f) hotAt = t; hotN = n;
                bool loud = false; for (float v : h.v.layerLevel) loud = loud || v > 2.0e-4f;
                if (sparksOn() && ((h.sounding && loud) || t - hotAt < 0.6)) for (int i = (int) (n * n * (h.slow ? 0.9f : 1.8f) + embers.r.nextFloat()); --i >= 0;)
                {
                    const float u = n * std::pow (embers.r.nextFloat(), 0.45f), a = kArc0 + kArc * u; const P2 out (std::sin (a), -std::cos (a));      // most come from near the tip
                    embers.fling (mid() + out * (rad + 3), out, heat (u + 0.15f, heated == 2));
                }
                if (const auto area = embers.step(); ! area.isEmpty()) repaint (area);
            }
            void burn (G& g, P2 m, float q, float n) const
            {
                const int parts = juce::jmax (1, (int) (n * 48)); if (n < 0.002f) return;
                for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < parts; ++i)
                {
                    const float a = n * (float) i / (float) parts, b = juce::jmin (n, n * ((float) i + 1.3f) / (float) parts); juce::Path p; p.addCentredArc (m.x, m.y, q, q, 0, kArc0 + kArc * a, kArc0 + kArc * b, true);
                    const Col k = heat (a, heated == 2); g.setColour (pass == 0 ? k.withAlpha (0.2f) : k); g.strokePath (p, juce::PathStrokeType (pass == 0 ? 13.0f : 4.5f));
                }
                const float a = kArc0 + kArc * n; const P2 tip (m.x + q * std::sin (a), m.y - q * std::cos (a)); const Col k = heat (n, heated == 2);
                g.setColour (k.withAlpha (0.3f)); g.fillEllipse (R (18, 18).withCentre (tip)); g.setColour (col (0xfdf8f2u)); g.fillEllipse (R (7, 7).withCentre (tip));
            }
            P2 mid() const { return { (float) getWidth() * 0.5f, rad + 9 + lift }; }
            R valueArea() const override { return R (juce::jmax (40.0f, 2 * rad - 6), 17).withCentre (mid()); }
            bool clickTypes() const override { return false; }
            void paint (G& g) override
            {
                const P2 m = mid(); const bool ok = alive(), busy = ok && (dragging || h.touched == c); const float al = ok ? 1.0f : dimmed(), n = norm(), q = rad + 3;
                g.setOpacity (1); ringDial (g, m, rad, n, twoSided() ? zero() : 0.0f, colour, ok, hot, dragging, true, h.rowsOf (c) == 0); if (heated != 0 && ok) { { juce::Path star; for (int v = 0; v <= 5; ++v) { const float a = (float) (v * 2 % 5) * juce::MathConstants<float>::twoPi / 5; const P2 q_ (m.x + rad * 0.78f * std::sin (a), m.y - rad * 0.78f * std::cos (a)); if (v == 0) star.startNewSubPath (q_); else star.lineTo (q_); } g.setColour (colour.withAlpha (0.22f)); g.strokePath (star, juce::PathStrokeType (1.0f)); } burn (g, m, q, n); embers.draw (g); } trail.draw (g, m, q, heated != 0 ? heat (n, heated == 2) : colour);
                int at = 0; for (int i = 0; i < kRows && at < 2; ++i) if (const auto& r = h.st().row[(size_t) i]; r.used() && r.dest == c && r.on)
                {
                    const float a = h.rowDepth (i), lo_ = juce::jlimit (0.0f, 1.0f, r.both ? n - std::abs (a) : juce::jmin (n, n + a)), hi_ = juce::jlimit (0.0f, 1.0f, r.both ? n + std::abs (a) : juce::jmax (n, n + a)); juce::Path p; const float d = q + 4.0f + 2.8f * (float) at++; p.addCentredArc (m.x, m.y, d, d, 0, -2.3562f + 4.7124f * lo_, -2.3562f + 4.7124f * hi_, true); g.setColour (srcCol (r.source)); g.strokePath (p, juce::PathStrokeType (1.7f));
                }
                if (key && hasKeyboardFocus (false)) { g.setColour (col (T().value)); g.drawEllipse (R (2 * q + 9, 2 * q + 9).withCentre (m), 1.2f); }
                if (h.learnt (c) == -1) { g.setColour (col (T().solo)); g.drawEllipse (R (2 * q + 12, 2 * q + 12).withCentre (m), 1.6f); }
                if (box == nullptr && (! resting (num ? num (h.get (c)) : shown()) || hot || busy)) { const float room = 2 * rad - 13; float px = numSize; const Str s = num ? num (h.get (c)) : shown(); Str v = s; while (px > 9 && wide (v, mono (px)) > room) px -= 0.25f; if (wide (v, mono (px)) > room) { float unused; v = fitValue (s, room, unused); } const auto f = serif (heated != 0 ? 28.0f : px); text (g, v, R (2 * rad, heated != 0 ? 36.0f : 20.0f).withCentre (m), f, col (busy ? T().accentText : T().text, al), Just::centred); }
                if (named_) text (g, label, R (0, mid().y + rad + 9, (float) getWidth(), 16), named (label, (float) getWidth(), nameSize), col (busy ? T().accentText : hot ? T().text : T().text2, al), Just::centred);
            }
        };
        struct LineSlider : ValueCtl      // its word, then the track
        {
            using ValueCtl::ValueCtl; float nameW = 44;
            bool clickTypes() const override { return false; }
            void mouseDown (const juce::MouseEvent& e) override { dragPx = (float) juce::jmax (30, getWidth() - (int) nameW - 14); ValueCtl::mouseDown (e); }
            void paint (G& g) override
            {
                const auto r = getLocalBounds().toFloat(); const float al = alive() ? 1.0f : dimmed(); const bool busy = dragging || h.touched == c; text (g, label, r.withWidth (nameW), plex (11.5f), col (busy ? T().accentText : T().muted, al));
                sliderTrack (g, r.withTrimmedLeft (nameW + 7).withTrimmedRight (7), norm(), zero(), colour, hot || dragging, al); if (key && hasKeyboardFocus (false)) ring (g, r);
            }
        };
        struct MacroSlider : ValueCtl
        {
            using ValueCtl::ValueCtl;
            bool clickTypes() const override { return false; }
            void mouseDown (const juce::MouseEvent& e) override { dragPx = (float) juce::jmax (30, getWidth() - 14); ValueCtl::mouseDown (e); }
            void paint (G& g) override
            {
                const auto r = getLocalBounds().toFloat(); const bool busy = dragging || h.touched == c; const auto v = shown(); const float vw = wide (v, mono (11)) + 2;
                text (g, label, R (0, 0, r.getWidth() - vw - 4, 13), plex (11.5f, 1), col (busy ? T().accentText : T().text)); if (! resting (v) || hot || busy) text (g, v, R (r.getWidth() - vw, 0, vw, 13), mono (11), col (T().muted), Just::centredRight);
                sliderTrack (g, R (7, 13, r.getWidth() - 14, 11), norm(), zero(), col (busy ? T().accent : T().value), hot || dragging);
                for (int i = 0, k = 0; i < kRows && k < 3; ++i) if (const auto& q = h.st().row[(size_t) i]; q.used() && q.dest == c && q.on) { g.setColour (srcCol (q.source)); g.fillEllipse (r.getWidth() - vw - 8 - 6.0f * (float) k++, 4, 4, 4); }
                if (key && hasKeyboardFocus (false)) ring (g, r);
            }
        };
        std::vector<int> routesOf (Host& h, int c) { std::vector<int> o; for (int i = 0; i < kRows; ++i) if (const auto& r = h.st().row[(size_t) i]; r.used() && r.dest == c) o.push_back (i); return o; }
        Str depthText (Host& h, int i) { const int a = juce::roundToInt (h.get (pRows + i)); return (a > 0 ? "+" : "") + Str (a); }
        struct RouteCard : Ctl      // every modulator on one dial: drag its bar for the depth, the cross takes it off
        {
            static constexpr float kRow = 22, kWide = 196;
            RouteCard (Host& x, int control_) : Ctl (x), c (control_) { setTitle ("What moves this dial"); }
            int c, held = -1; float was = 0; std::uint64_t seen = 0;
            static int heightFor (Host& h, int c) { return 22 + (int) (kRow * (float) routesOf (h, c).size()) + 4; }
            void tick() override { std::uint64_t k = 1; for (int i : routesOf (h, c)) k = stir (stir (k, (float) i), h.get (pRows + i)); if (k != seen) { seen = k; repaint(); } }
            void paint (G& g) override
            {
                const auto r = getLocalBounds().toFloat(); g.setColour (col (T().tabClosed)); g.fillRoundedRectangle (r, 7); g.setColour (col (T().line2)); g.drawRoundedRectangle (r.reduced (0.5f), 7, 1);
                text (g, "Moves " + h.destName (c), R (8, 3, r.getWidth() - 16, 16), plex (10.5f), col (T().muted)); int n = 0;
                for (int i : routesOf (h, c))
                {
                    const float y = 22 + kRow * (float) n++; const int src = h.st().row[(size_t) i].source; const float a = juce::jlimit (-1.0f, 1.0f, h.get (pRows + i) * 0.01f);
                    text (g, srcName (src), R (8, y, 62, 18), plex (11, 1), col (T().text)); const R bar (72, y + 7, 70, 4); g.setColour (col (T().line, 0.8f)); g.fillRoundedRectangle (bar, 2); g.setColour (srcCol (src)); g.fillRect (R (bar.getCentreX() + juce::jmin (0.0f, a) * 35, bar.getY(), std::abs (a) * 35, 4)); g.fillEllipse (R (8, 8).withCentre ({ bar.getCentreX() + a * 35, bar.getCentreY() }));
                    text (g, depthText (h, i), R (142, y, 30, 18), mono (10.5f), col (T().text), Just::centredRight);
                    const P2 x (r.getWidth() - 12, y + 9); g.setColour (col (T().muted)); g.drawLine (x.x - 3.5f, x.y - 3.5f, x.x + 3.5f, x.y + 3.5f, 1.3f); g.drawLine (x.x - 3.5f, x.y + 3.5f, x.x + 3.5f, x.y - 3.5f, 1.3f);
                }
            }
            int rowAt (float y) const { const auto l = routesOf (h, c); const int n = (int) std::floor ((y - 22) / kRow); return n >= 0 && n < (int) l.size() ? l[(size_t) n] : -1; }
            void mouseDown (const juce::MouseEvent& e) override
            {
                held = -1; const int i = rowAt (e.position.y); if (i < 0) return;
                if (e.position.x > (float) getWidth() - 22) { h.edit ([i] (State& st) { st.row[(size_t) i] = Row {}; }); h.status = "Taken off."; h.remake(); return; }
                held = i; was = h.get (pRows + i); h.p.begin (pRows + i);
            }
            void mouseDrag (const juce::MouseEvent& e) override { if (held >= 0) { h.p.setValue (pRows + held, juce::jlimit (-100.0f, 100.0f, std::round (was + (float) e.getDistanceFromDragStartX() * 1.4f))); repaint(); } }
            void mouseUp (const juce::MouseEvent&) override { if (held >= 0) h.p.end (pRows + held); held = -1; }
            void mouseDoubleClick (const juce::MouseEvent& e) override { if (const int i = rowAt (e.position.y); i >= 0) h.change (pRows + i, 0); }
        };
        struct ModChip : Ctl      // what moves the dial above it, and how far: drag for the depth, hover for all of it
        {
            ModChip (Host& x, int control_) : Ctl (x), c (control_) { setWantsKeyboardFocus (true); setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor); tip = "Drag for the depth. Click for another modulator."; }
            int c; float was = 0; bool dragging = false; double near_ = 0; std::unique_ptr<RouteCard> card; std::uint64_t seen = 0;
            int row() const { const auto l = routesOf (h, c); return l.empty() ? -1 : l.front(); }
            void tick() override
            {
                const int i = row(); const auto k = i < 0 ? 0 : stir (stir (1, h.get (pRows + i)), (float) routesOf (h, c).size() + (hot || dragging ? 0.5f : 0.0f)); if (k != seen) { seen = k; repaint(); }
                const double now = Host::nowMs(); if (i >= 0 && (hot || dragging || (card != nullptr && (card->isMouseOver (true) || card->held >= 0)))) near_ = now;
                if (card != nullptr) { if (i < 0 || now - near_ > 300) card.reset(); else card->tick(); }
                else if (i >= 0 && hot && ! dragging) show_();
            }
            void show_()
            {
                if (h.root == nullptr) return; card = std::make_unique<RouteCard> (h, c); const int w = (int) RouteCard::kWide, hh = RouteCard::heightFor (h, c); const auto at = h.root->getLocalArea (this, getLocalBounds());
                card->setBounds (juce::jlimit (4, h.root->getWidth() - w - 4, at.getCentreX() - w / 2), at.getY() - hh - 1, w, hh); h.root->addAndMakeVisible (*card);
            }
            void paint (G& g) override
            {
                const int i = row(); if (i < 0) return; const auto r = getLocalBounds().toFloat(); const int s = h.st().row[(size_t) i].source; flatKey (g, r.reduced (1, 0.5f), hot || dragging); if (key) ring (g, r, kBtn);
                const int more = (int) routesOf (h, c).size() - 1; const Str words = hot || dragging ? depthText (h, i) + " %" : srcShort (s) + (more > 0 ? " +" + Str (more) : " " + depthText (h, i));
                text (g, words, r.reduced (2, 0).translated (0, -0.5f), plex (10), col (T().text2), Just::centred); const float a = juce::jlimit (-1.0f, 1.0f, h.get (pRows + i) * 0.01f), half = r.getWidth() * 0.5f - 6; g.setColour (srcCol (s)); g.fillRect (R (r.getCentreX() + juce::jmin (0.0f, a) * half, r.getBottom() - 2.5f, juce::jmax (2.0f, std::abs (a) * half), 1.8f));
            }
            void mouseDown (const juce::MouseEvent& e) override { dragging = false; const int i = row(); if (i >= 0 && ! e.mods.isPopupMenu()) was = h.get (pRows + i); }
            void mouseDrag (const juce::MouseEvent& e) override
            {
                const int i = row(); if (i < 0 || e.mods.isPopupMenu()) return; if (! dragging) { if (e.getDistanceFromDragStart() < 3) return; dragging = true; h.p.begin (pRows + i); }
                const float v = juce::jlimit (-100.0f, 100.0f, std::round (was + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) * (e.mods.isShiftDown() ? 0.15f : 0.8f))); h.p.setValue (pRows + i, v); h.status = srcName (h.st().row[(size_t) i].source) + " moves " + h.destName (c) + " by " + depthText (h, i) + " %"; repaint();
            }
            void mouseUp (const juce::MouseEvent& e) override
            {
                const int i = row(); if (dragging) { dragging = false; if (i >= 0) h.p.end (pRows + i); return; } if (i < 0 || ! getLocalBounds().contains (e.getPosition())) return; card.reset(); juce::PopupMenu m; juce::Component::SafePointer<ModChip> s (this); const int src = h.st().row[(size_t) i].source;
                m.addSectionHeader (srcName (src) + " moves " + h.destName (c)); for (int a : { 100, 50, 25, 10, -10, -25, -50, -100 }) m.addItem ((a > 0 ? "+" : "") + Str (a) + " %", true, juce::roundToInt (h.get (pRows + i)) == a, [s, i, a] { if (s) s->h.change (pRows + i, (float) a); });
                m.addSeparator(); m.addItem ("Another source for this one...", [s, i] { if (s) pickSource (s->h, *s, "None", [s, i] (int v) { if (s && v > 0) { s->h.edit ([i, v] (State& st) { st.row[(size_t) i].source = (std::int16_t) v; }); s->h.remake(); } }); });
                m.addItem ("Remove", [s, i] { if (s) { s->h.edit ([i] (State& st) { st.row[(size_t) i] = Row {}; }); s->h.remake(); } });
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withParentComponent (h.root));
            }
        };

        //====================================================================== effects
        const char* const kEffect[kFx] = { "Drive", "Chorus", "Transient", "EQ", "Compressor", "Tape stop", "Delay", "Grain", "Afterimage", "Reverb" };
        const int kEffectAt[10] = { xDrive, xTransient, xComp, xDelay, xAfter, xChorus, xEq, xTape, xGrain, xReverb };      // as the tiles stand, down the left and then the right
        struct FxTile : Ctl
        {
            FxTile (Host& x, int f_) : Ctl (x), f (f_) { setWantsKeyboardFocus (true); setTitle (kEffect[f_]); tip = Str (kEffect[f_]) + ": click to open it below, click its picture to switch it on or off, right-click for its presets."; }
            int f; Str was; LiveToy toy;
            R toyBox() const { return { 3, ((float) getHeight() - 24) * 0.5f, 24, 24 }; }
            Str words() const
            {
                if (! h.on (fxOn (f))) return "off";
                auto v = [this] (int d) { return h.get (fxP (f, d)); };
                switch (f) { case xDrive: return "+" + Str (juce::roundToInt (v (0))) + " dB"; case xChorus: return Str (juce::roundToInt (v (0))) + " voices"; case xTransient: return (v (0) >= 0 ? "+" : "") + Str (juce::roundToInt (v (0))) + " attack"; case xEq: return "8 bands"; case xComp: return Str (v (1), 1) + " : 1"; default: return "Mix " + Str (juce::roundToInt (v (kFxDials[f] - 1))) + " %"; }
            }
            void flip() { const bool was_ = h.on (fxOn (f)); h.change (fxOn (f), was_ ? 0.0f : 1.0f); if (was_ && h.focusFx == f) h.focusFx = -1; h.remake(); repaint(); }
            void open() { h.focusFx = f; h.status = Str (kEffect[f]) + " is open."; h.remake(); repaint(); }
            void tick() override { const bool moved = toy.updateFx (h, f, 48, 48); const Str n = words() + (h.st().fxBypass ? "-" : "") + (h.focusFx == f ? "*" : ""); if (n != was) { was = n; repaint(); } else if (moved) repaint (toyBox().toNearestInt()); }
            void paint (G& g) override
            {
                const auto r = getLocalBounds().toFloat(); const bool on = h.on (fxOn (f)), live = on && ! h.st().fxBypass; const R b = r.reduced (1, 0.5f); const Col k = tinted (kFxTint[f]); if (live) flatOn (g, b, k, hot); else flatKey (g, b, hot); if (key) ring (g, r, kBtn);
                g.setColour (col (T().inset, live ? 1.0f : 0.45f)); g.fillEllipse (toyBox()); g.setOpacity (live ? 1.0f : 0.4f); toy.draw (g, toyBox()); g.setOpacity (1);
                text (g, kEffect[f], R (31, 3, r.getWidth() - 34, 14), plex (11, 2), col (T().text, on ? 1.0f : 0.75f)); text (g, words(), R (31, 16, r.getWidth() - 34, 12), plex (9.5f), col (T().muted));
                if (h.focusFx == f) { g.setColour (col (T().text)); g.drawRoundedRectangle (b.reduced (2.5f), 9, 1.0f); }
            }
            void mouseUp (const juce::MouseEvent& e) override
            {
                if (! getLocalBounds().contains (e.getPosition())) return; if (e.mods.isPopupMenu()) { moduleMenu (h, *this, -1, f); return; }
                if (toyBox().expanded (3, 4).contains (e.position)) flip(); else open();
            }
            bool keyPressed (const juce::KeyPress& k) override { if (k.isKeyCode (juce::KeyPress::returnKey)) { open(); return true; } if (k.isKeyCode (juce::KeyPress::spaceKey)) { flip(); return true; } return false; }
        };

        //====================================================================== takes and delivery
        juce::StringArray writeLists (const juce::StringArray& files, const Format& f, const juce::File& folder, const Str& event, const std::vector<float>& hits)      // the lists that go with a set; hits: one a file
        {
            juce::StringArray made; if (files.isEmpty()) return made;
            if (f.wwise)
            {
                Str s = "Audio File\tObject Path\tObject Type\n"; for (const auto& p : files) s << p << "\t\\Actor-Mixer Hierarchy\\Default Work Unit\\<Random Container>sfx_" << event << "\\<Sound SFX>" << juce::File (p).getFileNameWithoutExtension() << "\tSound SFX\n";
                const auto to = folder.getChildFile (event + "_wwise_import.txt"); if (to.replaceWithText (s, false, false, "\n")) made.add (to.getFullPathName());
            }
            if (f.fmod)
            {
                Str s = "event,file,hit_seconds\n"; for (int i = 0; i < files.size(); ++i) s << "event:/sfx/" << event << "," << juce::File (files[i]).getFileName() << "," << Str (i < (int) hits.size() ? hits[(size_t) i] : 0.0f, 4) << "\n";
                const auto to = folder.getChildFile (event + "_fmod.csv"); if (to.replaceWithText (s, false, false, "\n")) made.add (to.getFullPathName());
            }
            return made;
        }
        std::vector<float> hitsOf (const std::vector<FileItem>& items, float planned)      // each take's own hit where it carries one
        {
            std::vector<float> o; for (const auto& i : items) o.push_back (i.clip != nullptr && i.clip->hit >= 0 ? (float) ((double) i.clip->hit / i.clip->sr) : planned); return o;
        }
        struct FilterSend : Ctl      // over Filter 1's curve while this layer passes no filter: a drag on it sends the layer there and tunes it
        {
            FilterSend (Host& x, int l_) : Ctl (x), l (l_) { setTitle ("Send to Filter 1"); tip = "This layer passes no filter. Drag here: it goes through Filter 1, cutoff across, resonance up."; setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
            int l; bool sent = false;
            void paint (G& g) override { if (sent) return; const auto r = getLocalBounds().toFloat(); g.setColour (col (Scr().inset, hot ? 0.55f : 0.72f)); g.fillRoundedRectangle (r, 6); text (g, "Not filtered: drag to send", r, plex (10.5f, 1), col (Scr().value), Just::centred); }
            void put_ (P2 at) { const float x = juce::jlimit (0.0f, 1.0f, at.x / (float) getWidth()), y = juce::jlimit (0.0f, 1.0f, 1 - at.y / (float) getHeight()); h.change (filterP (0, fCutoff), valueOf (control (filterP (0, fCutoff)), x)); h.change (filterP (0, fReso), valueOf (control (filterP (0, fReso)), y * 0.8f)); }
            void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) return; sent = true; h.change (layerS (l, sToF1), 1); if (! h.on (filterS (0, gOn))) h.change (filterS (0, gOn), 1); h.status = h.nodeName (l) + " now goes through Filter 1."; repaint(); }
            void mouseDrag (const juce::MouseEvent& e) override { if (sent && e.getDistanceFromDragStart() > 3) put_ (e.position); }
            void mouseUp (const juce::MouseEvent&) override { if (! sent) return; h.audition(); h.remake(); }
        };
        // a layer dial turned into "how far the playing moves it": up or down from the middle, an ordinary matrix row underneath
        struct AmountKnob : Ctl
        {
            AmountKnob (Host& x, int src_, int dest_, const Str& n, Col k) : Ctl (x), src (src_), dest (dest_), name (n), colour (k) { setTitle (n + " amount"); tip = "How far " + srcName (src).toLowerCase() + " moves " + n + ". Drag up or down; double-click takes it off."; setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
            int src, dest; Str name; Col colour; float from = 0, was = -999;
            int rowOf() const { for (int i = 0; i < kRows; ++i) if (const auto& r = h.st().row[(size_t) i]; r.used() && r.source == src && r.dest == dest) return i; return -1; }
            float amount() const { const int r = rowOf(); return r < 0 ? 0.0f : h.get (pRows + r); }
            void tick() override { const float a = amount(); if (a != was) { was = a; repaint(); } }
            void paint (G& g) override
            {
                const auto r = getLocalBounds().toFloat(); const bool can = routable (dest); const float a = can ? amount() : 0.0f; const P2 c (r.getCentreX(), 34); const float rad = 25;
                g.setColour (col (T().inset)); g.fillEllipse (R (2 * rad, 2 * rad).withCentre (c)); juce::Path track; track.addCentredArc (c.x, c.y, rad + 3, rad + 3, 0, -2.3562f, 2.3562f, true); g.setColour (col (T().line2)); g.strokePath (track, juce::PathStrokeType (2.0f));
                if (a != 0) { juce::Path arc; arc.addCentredArc (c.x, c.y, rad + 3, rad + 3, 0, 0, 2.3562f * juce::jlimit (-1.0f, 1.0f, a / 100), true); g.setColour (colour); g.strokePath (arc, juce::PathStrokeType (3.0f)); }
                g.setColour (col (T().line2)); g.drawLine (c.x, c.y - rad - 6, c.x, c.y - rad, 1.5f);
                text (g, ! can ? Str ("-") : a == 0 ? Str ("0") : (a > 0 ? "+" : "") + Str (juce::roundToInt (a)) + "%", R (c.x - rad, c.y - 8, 2 * rad, 16), mono (11.5f), col (a != 0 ? T().value : T().muted), Just::centred);
                text (g, name, R (0, 63, r.getWidth(), 15), plex (11.5f), col (T().text2), Just::centred);
                if (hot && can) { g.setColour (colour.withAlpha (0.7f)); g.drawEllipse (R (2 * rad, 2 * rad).withCentre (c), 1.2f); }
            }
            void put_ (float a) { int r = rowOf(); if (r < 0) { if (a == 0 || ! h.connect (src, dest, a)) return; r = rowOf(); } if (r >= 0) h.change (pRows + r, a); }
            void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) return; from = amount(); }
            void mouseDrag (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu() || ! routable (dest) || e.getDistanceFromDragStart() < 3) return; float a = juce::jlimit (-100.0f, 100.0f, std::round (from - (float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.2f : 0.8f))); if (std::abs (a) < 3) a = 0; put_ (a); h.status = srcName (src) + " moves " + h.destName (dest) + " by " + Str (juce::roundToInt (a)) + " %."; }
            void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && e.getDistanceFromDragStart() >= 3) { h.audition(); h.remake(); } }
            void mouseDoubleClick (const juce::MouseEvent&) override { const int r = rowOf(); if (r < 0) return; h.edit ([r] (State& s) { s.row[(size_t) r] = Row {}; }); h.status = "Taken off."; h.remake(); }
        };
        struct DragButton : Ctl      // files to drag into the game's folder or the DAW
        {
            DragButton (Host& x, const Str& t, std::function<juce::StringArray()> f) : Ctl (x), label (t), files (std::move (f)) { setTitle (t); setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
            Str label; std::function<juce::StringArray()> files; bool going = false; float px = 12; bool fellFace = false;
            void paint (G& g) override { const auto r = getLocalBounds().toFloat(); flatKey (g, r.reduced (1), hot, isMouseButtonDown()); if (key) ring (g, r, kBtn); const auto f = fellFace ? fell (px) : plex (px, 1); text (g, label, r.reduced (3, 0), f, col (hot ? T().text : T().text2), Just::centred); }
            void mouseDown (const juce::MouseEvent&) override { going = false; }
            void mouseDrag (const juce::MouseEvent& e) override { if (! going && e.getDistanceFromDragStart() > 5) { going = true; const auto f = files(); if (! f.isEmpty()) { h.status = Str (f.size()) + " to drag. They also stay in " + h.p.shop().format.place().getFullPathName() + "."; juce::DragAndDropContainer::performExternalDragDropOfFiles (f, false, this); } } }
            void mouseUp (const juce::MouseEvent&) override { if (! going) h.status = "Drag this into your project or a folder."; }
        };
        struct TakeCell : Ctl
        {
            TakeCell (Host& x, int i_) : Ctl (x), i (i_) { setOpaque (true); setWantsKeyboardFocus (true); setTitle ("Take " + Str (i_ + 1)); tip = "Click to hear it. The star keeps it for export, the arrow rolls it again, drag it out; right-click for more."; }
            int i; bool going = false; std::uint64_t seen = 0; float at = -1;
            Shop& w() const { return h.p.shop(); } const Shop::Slot& slot() const { return w().slot[(size_t) i]; }
            bool there() const { return i < w().setCount; }
            void tick() override
            {
                const auto& s = slot(); const bool play = there() && s.clip != nullptr && w().isPlaying (s.clip.get()); const float now = play ? w().playAt() : -1.0f;
                std::uint64_t k = stir (stir (stir (T().bg, (float) (there() ? s.state : -1)), s.chosen ? 1.0f : 0.0f), now); k = stir (stir (k, s.pic[3] + s.pic[40] * 7 + s.pic[90] * 13), (float) w().setCount); if (k != seen) { seen = k; at = now; repaint(); }
            }
            void paint (G& g) override
            {
                const auto r = getLocalBounds().toFloat(); g.fillAll (col (T().panel)); const bool ok = there() && slot().state == 2, play = at >= 0;
                g.setColour (juce::Colours::white.withAlpha (&T() == &kLight ? 0.95f : 0.10f)); g.fillRoundedRectangle (r.reduced (0.5f).withTrimmedTop (2), 8);      // a window sunk into the plate
                g.setColour (col (T().inset)); g.fillRoundedRectangle (r.reduced (0.5f).withTrimmedBottom (1.5f), 8);
                { juce::Graphics::ScopedSaveState keep (g); juce::Path in; in.addRoundedRectangle (r.reduced (0.5f).withTrimmedBottom (1.5f), 8); g.reduceClipRegion (in); g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawRoundedRectangle (r.translated (0, 2.0f), 9, 2.5f); }
                g.setColour (play ? col (T().accent) : col (hot ? T().line2 : T().panelLine)); g.drawRoundedRectangle (r.reduced (1).withTrimmedBottom (1.5f), 8, play ? 2.0f : 1.0f);
                text (g, Str (i + 1).paddedLeft ('0', 2), R (7, 3, 30, 13), mono (10), play ? col (0xf08a4a) : kScreenMuted);
                if (there() && (slot().state == 2 || slot().state == 3))
                {
                    const float x = r.getRight() - 11; if (slot().chosen) { juce::Path st; st.addStar ({ x, 9.5f }, 5, 2.4f, 5.6f); g.setColour (col (T().accent)); g.fillPath (st); } else { juce::Path a; a.addCentredArc (x, 9.5f, 4, 4, 0, 0.9f, 6.0f, true); g.setColour (kScreenMuted); g.strokePath (a, juce::PathStrokeType (1.2f)); juce::Path t; t.addTriangle (x + 0.4f, 3.2f, x + 5.2f, 5.6f, x + 1, 8.2f); g.fillPath (t); }
                }
                if (ok) { const auto& p = slot().pic; float top = 1.0e-4f; for (float v : p) top = juce::jmax (top, v); const R q (7, 17, r.getWidth() - 14, r.getHeight() - 22); const int n = (int) (q.getWidth() / 3); g.setColour (play ? col (T().accent) : kScreenInk.withAlpha (0.88f)); for (int k = 0; k < n; ++k) { float m = 0; for (int z = k * 128 / n; z < (k + 1) * 128 / n; ++z) m = juce::jmax (m, p[(size_t) z]); const float hh = juce::jmax (1.0f, q.getHeight() * m / top); g.fillRect (R (q.getX() + 3.0f * (float) k, q.getCentreY() - hh * 0.5f, 1.7f, hh)); } if (play) { g.setColour (kScreenInk); g.fillRect (R (q.getX() + q.getWidth() * juce::jmin (1.0f, at), q.getY(), 1.2f, q.getHeight())); } }
                else { const Str t = ! there() ? (i == 0 && w().setCount == 0 ? "press New" : "") : slot().state == 1 ? "making" : slot().state == 3 ? "none found" : i == 0 ? "press New" : ""; text (g, t, R (0, 20, r.getWidth(), 20), plex (10.5f), kScreenMuted, Just::centred); }
                ring (g, r, 8);
            }
            void mouseDown (const juce::MouseEvent& e) override
            {
                going = false; if (! e.mods.isPopupMenu() || ! there()) return; juce::PopupMenu m; const bool ok = slot().state == 2; m.addSectionHeader ("Take " + Str (i + 1)); juce::Component::SafePointer<TakeCell> s (this);
                m.addItem ("Keep for export", ok, slot().chosen, [s] { if (s) { auto& x = s->w().slot[(size_t) s->i]; x.chosen = ! x.chosen; } });
                m.addItem ("Roll this one again", [s] { if (s) s->w().again (s->i); }); m.addItem ("Use it as the sound", ok, false, [s] { if (s) { s->w().useSlot (s->i); s->h.remake(); } });
                m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (h.root).withMousePosition());
            }
            void mouseDrag (const juce::MouseEvent& e) override
            {
                if (going || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 6 || ! there() || slot().state != 2) return; going = true; const auto f = w().format;
                std::vector<FileItem> one { { Shop::fileName (f.pattern, Shop::eventName (w().name()), i + 1), slot().clip } }; Str why; const auto got = writeFiles (one, f.place(), f, nullptr, why); if (got.isEmpty()) { h.status = why; return; } juce::DragAndDropContainer::performExternalDragDropOfFiles (got, false, this);
            }
            void mouseUp (const juce::MouseEvent& e) override
            {
                if (going || e.mods.isPopupMenu() || ! there() || ! getLocalBounds().contains (e.getPosition())) return;
                if (e.y < 18 && e.x > getWidth() - 22 && (slot().state == 2 || slot().state == 3)) { auto& x = w().slot[(size_t) i]; if (x.chosen) x.chosen = false; else w().again (i); repaint(); return; }
                if (e.y < 18 && e.x > getWidth() - 40 && e.x <= getWidth() - 22 && slot().state == 2) { w().slot[(size_t) i].chosen = true; repaint(); return; }
                if (slot().state != 2) return; if (w().isPlaying (slot().clip.get())) w().silence(); else w().play (slot().clip);
            }
            void mouseDoubleClick (const juce::MouseEvent& e) override { if (there() && slot().state == 2 && e.y >= 18) { w().slot[(size_t) i].chosen = ! w().slot[(size_t) i].chosen; repaint(); } }
            bool keyPressed (const juce::KeyPress& k) override { if (! k.isKeyCode (juce::KeyPress::returnKey) || ! there() || slot().state != 2) return false; w().play (slot().clip); return true; }
        };
        struct NameField : Ctl      // the pattern of the file names
        {
            explicit NameField (Host& x) : Ctl (x) { setWantsKeyboardFocus (true); setTitle ("File name pattern"); tip = "How files are named. {event} is the sound's name, {take:00} the take's number."; } Str was;
            Str sample() const { const auto& w = h.p.shop(); return Shop::fileName (w.format.pattern, Shop::eventName (w.name()), 1) + (w.format.type == 0 ? ".wav" : w.format.type == 1 ? ".aif" : ".flac"); }
            void tick() override { const Str n = h.p.shop().format.pattern + sample(); if (n != was) { was = n; repaint(); } }
            void paint (G& g) override
            {
                const auto r = getLocalBounds().toFloat(); g.setColour (col (T().inset)); g.fillRoundedRectangle (r, 7); ring (g, r, 7); if (box != nullptr) return;
                const Str p = h.p.shop().format.pattern, s = sample(); const float pw = wide (p, mono (11)) + 2, sw = r.getWidth() - 20 - pw - 10; text (g, p, R (9, 0, juce::jmin (pw, r.getWidth() - 18), r.getHeight()), mono (11), kScreenInk); if (sw > 60) text (g, s, R (r.getWidth() - 9 - sw, 0, sw, r.getHeight()), mono (10), kScreenMuted, Just::centredRight);
            }
            void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) edit(); } bool keyPressed (const juce::KeyPress& k) override { if (! k.isKeyCode (juce::KeyPress::returnKey)) return false; edit(); return true; }
            void edit() { typeIn (getLocalBounds().toFloat(), h.p.shop().format.pattern, [this] (const Str& s) -> Str { auto& f = h.p.shop().format; f.pattern = s.trim().isEmpty() ? Str ("sfx_{event}_{take:00}") : s.trim(); f.save(); repaint(); return {}; }); }
        };

        //====================================================================== the swell before the hit, on its own sheet
        void openSwell (Host& h)
        {
            sheet (h, R (200, 150, 640, 92), { { "Swell", col (T().accent) } }, [] (Panel& p, int)
            {
                Host& H = p.h; sheetHead (p, "Swell", "The hit, reversed and reverbed, rises into it. All else comes later.");
                auto close = [&H] { H.remake(); closeSheet (H); };
                for (int i = 0; i < 5; ++i)
                {
                    const float sec = swell::kLengths[i];
                    auto& b = p.button (R (12.0f + 72.0f * (float) i, 50, 66, 26), Str (sec) + " s", [&H, sec, close] { H.status = "Making the swell..."; H.p.shop().makeSwell (sec); close(); });
                    b.primary = i == 2;
                }
                p.button (R (500, 50, 128, 26), "Remove the swell", [&H, close] { auto s = H.p.heard(); if (swell::remove (s, H.p.tempo())) { H.p.applySound (s); H.status = "The swell is taken out."; } else H.status = "This sound has no swell."; close(); });
            }, 0);
        }

        //====================================================================== the composer, on its own sheet
        // one place for chance: roll parts of this sound as far as asked, or compose a new one from what it does, what it is made of and how big it is
        void openComposer (Host& h)
        {
            static int start = 0, far_ = 1; static std::uint32_t parts = (1u << gEngines) | (1u << gSounds) | (1u << gFilters) | (1u << gEnvelopes);
            sheet (h, R (300, 140, 640, 212), { { "Dice", col (T().accent) } }, [] (Panel& p, int)
            {
                Host& H = p.h; sheetHead (p, "Dice", "Roll this sound, or make a new one."); const Col m = col (T().muted);
                auto row = [&p, m] (float y, const char* n) { p.note (R (14, y, 80, 22), n, m, 11.5f, Just::centredLeft, 1); };
                row (46, "Start from"); p.seg (R (100, 46, 300, 22), { "This sound", "A new sound" }, [] { return start; }, [&H] (int v) { start = v; H.remake(); });
                if (start == 1)
                {
                    row (80, "New one"); auto pick = [&p, &H] (float x, float w, juce::StringArray items, int CabalProcessor::* which) { p.menu (R (x, 80, w, 22), std::move (items), [&H, which] { return H.p.*which; }, [&H, which] (int v) { H.p.*which = v; }); };
                    pick (100, 190, list (compose::kAction), &CabalProcessor::composeAction); pick (298, 170, list (compose::kMaterial), &CabalProcessor::composeMaterial); pick (476, 150, list (compose::kSize), &CabalProcessor::composeSize);
                }
                else
                {
                    row (80, "Parts");
                    static const struct { const char* n; std::uint32_t bits; } part[7] = { { "Sources", (1u << gEngines) | (1u << gSounds) }, { "Filters", 1u << gFilters }, { "Envelopes", 1u << gEnvelopes }, { "Movement", (1u << gModulators) | (1u << gMatrix) }, { "Ties", 1u << gTies }, { "Effects", 1u << gEffects }, { "Levels", 1u << gMixPad } };
                    for (int i = 0; i < 7; ++i) { const auto bits = part[i].bits; auto& b = p.button (R (100 + 75.5f * (float) i, 80, 72, 22), part[i].n, [&H, bits] { parts ^= bits; H.remake(); }); b.on = [bits] { return (parts & bits) != 0; }; b.px = 11.5f; }
                    row (114, "How far"); p.seg (R (100, 114, 340, 22), { "A little", "Some", "A lot", "Wild" }, [] { return far_; }, [] (int v) { far_ = v; });
                }
                auto make = [&H] (bool again)
                {
                    if (H.grain != nullptr) H.grain->ask (-1);
                    if (start == 1) { if (again) H.p.composeSeed = (std::uint32_t) (juce::Random::getSystemRandom().nextInt (899999) + 100000); if (! H.p.applyComposed()) return; for (int l = 0; l < kLayers; ++l) if (used (H, l)) { H.look (l, 0); break; } H.status = H.p.presetName (H.p.getPresetIndex()) + " is composed."; }
                    else { static const float reach[4] = { 0.18f, 0.35f, 0.62f, 1.0f }; if (! H.p.dice (parts, reach[juce::jlimit (0, 3, far_)], (std::uint32_t) juce::Random::getSystemRandom().nextInt (0x7fffffff) | 1u)) { H.status = "Choose at least one part to roll."; return; } H.status = "Rolled. Undo brings the last one back."; }
                    H.audition(); H.remake();
                };
                auto& a = p.button (R (420, 164, 100, 30), "Roll", [make] { make (false); }); a.primary = true; a.tip = "A new result."; p.button (R (528, 164, 98, 30), "Again", [make] { make (true); }).tip = "Another one of the same kind.";
            }, 0);
        }

        //====================================================================== the page
        //====================================================================== movement drawn over the sound: the gesture's curves on the timeline's own time
        struct MoveStrip : Ctl
        {
            static constexpr float kSide = 204;
            static Curve<32>& curve (Gesture& g, int n) { return n == 0 ? g.pitch : n == 1 ? g.level : g.lane[(size_t) (n - 2)]; }
            static float rest (int n) { return n == 0 ? 0.5f : n == 1 ? 1.0f : 0.0f; }
            MoveStrip (Host& x, const Screen& s) : Ctl (x), screen (s), n (juce::jlimit (0, 5, x.p.desk.lane - 1))
            {
                setTitle ("Movement"); setOpaque (false);
                box = std::make_unique<CurveBox> (h, 32, [this] { Gesture g = h.st().gesture; return curve (g, n); }, [this] (const CurveBox::C& c) { h.edit ([this, &c] (State& q) { wake (q.gesture); curve (q.gesture, n) = c; }); }, n < 2 ? col (Scr().value) : srcCol (mGest1 + n - 2, false));
                box->fill = rest (n) <= 0.01f; box->centre = n == 0; box->tip = "Double-click to add a point, drag a line to bend it. Right-click to clear.";
                box->drawn = [this] { Gesture g = h.st().gesture; return curve (g, n).n > 0; }; box->clear = [this] { h.edit ([this] (State& q) { curve (q.gesture, n).n = 0; }); };
                box->first = [this] { CurveBox::C o; o.n = 3; const float r = rest (n); o.p[0] = { 0, r, 0 }; o.p[1] = { 0.5f, r, 0 }; o.p[2] = { 1, r, 0 }; return o; };
                box->over = [this] (G& g, R q) { if (! box->drawn()) cnc::ui::text (g, "double-click to draw", q, plex (11.5f), col (Scr().muted), Just::centred); const float at = h.p.gestureRunning() ? h.p.gestureProgress() : -1.0f; if (at >= 0) { g.setColour (col (Scr().text, 0.30f)); g.fillRect (R (q.getX() + juce::jmin (1.0f, at) * q.getWidth(), q.getY(), 1, q.getHeight())); } };
                addAndMakeVisible (*box);
            }
            // the first line drawn switches the gesture on, as long as the timeline, with the tails left alone
            void wake (Gesture& g) { if (! g.on) { g.on = true; g.exact = false; g.seconds = juce::jlimit (0.05f, 60.0f, screen.range); } }
            const Screen& screen; int n; std::unique_ptr<CurveBox> box; Str said; int wide_ = -1;
            void tick() override
            {
                const float from = Screen::x0 - 8, W = (float) getWidth() - kSide; const int w = juce::roundToInt (juce::jlimit (60.0f, W, (screen.x1() - Screen::x0) * h.st().gesture.seconds / juce::jmax (0.01f, screen.range))) + 16;
                if (w != wide_) { wide_ = w; box->setBounds (juce::roundToInt (from) - 8, 4, w, getHeight() - 8); }
                box->tick(); const Str now = says(); if (now != said) { said = now; repaint(); }
            }
            Str says() const { if (n < 2) return n == 0 ? "Up and down by " + Str (juce::roundToInt (h.st().gesture.pitchRange)) + " semitones" : "Silent to full"; const int q = h.rowsFrom (mGest1 + n - 2); return q == 0 ? Str ("Moves nothing yet") : "Moves " + Str (q) + (q == 1 ? " control" : " controls"); }
            void paint (G& g) override
            {
                const auto r = getLocalBounds().toFloat(); face (g, r.reduced (0.5f), Face::plate, 10, col (T().panel).brighter (0.05f)); g.setColour (col (T().accent, 0.7f)); g.drawRoundedRectangle (r.reduced (1), 10, 1.0f);
                text (g, "Movement", R (12, 6, 120, 20), fell (16), col (T().text)); text (g, said, R (12, getHeight() - 24.0f, kSide - 30, 16), plex (10.5f), col (T().muted));
            }
        };

        struct Main : Page
        {
            Screen* screen = nullptr; std::array<LayerTile*, kLayers> tile {}; std::vector<std::unique_ptr<Ctl>> dyn, focus, pop; std::vector<std::unique_ptr<Ctl>>* into = &dyn; int builtH = 0, shownLayer = -1, shownEngine = -1, shownFx = -2, shownWay = -1, shownDrawer = -1;
            int way() const { return (h.on (layerS (h.layer, sToF1)) ? 1 : 0) + (h.on (layerS (h.layer, sToF2)) ? 2 : 0) + 4 * h.p.desk.view + 64 * (h.geti (fxS (xComp, vB)) != 0 ? 1 : 0) + 128 * h.p.desk.playAmt; }      // focus: the chosen layer's panel, built anew by itself; pop: what a card opened
            explicit Main (Host& x) : Page (x) { back = [this] (G& g) { cards (g); }; }
            float extra() const { return (float) (getHeight() - 820); }
            template <class C, class... A> C& put (R r, A&&... a) { auto u = std::make_unique<C> (h, std::forward<A> (a)...); auto& c = *u; c.setBounds (r.toNearestInt()); addAndMakeVisible (c); into->push_back (std::move (u)); return c; }
            Button& button (R r, const Str& s, std::function<void()> f, const Str& tip = {}) { auto& b = put<Button> (r, s, std::move (f)); b.tip = tip; b.px = 11.5f; return b; }
            Button& toggle (R r, const Str& s, std::function<void()> f, std::function<bool()> on, const Str& tip) { auto& b = button (r, s, std::move (f), tip); b.on = std::move (on); return b; }
            LineSlider& slider (R r, int c, const Str& n, float nameW, std::uint32_t colour) { auto& s = put<LineSlider> (r, c, n, col (colour)); s.nameW = nameW; return s; }
            void make() override { build(); repaint(); }
            void resized() override { if (getHeight() != builtH && getHeight() > 100) build(); }

            void cards (G& g)
            {
                const float e = extra();
                for (auto q : { R (13, 390, 150, 313), R (170, 390, 150, 313), R (327, 390, 470, 313), R (804, 390, 266, 313), R (1077, 390, 190, 313), R (13, 709, 833, 90), R (855, 709, 412, 90) }) { q = q.translated (0, e); if (g.clipRegionIntersects (q.expanded (3).toNearestInt())) face (g, q, Face::plate, 12, col (T().panel)); }
                const Col ink = col (T().text), muted = col (T().muted);
                text (g, "Epic", R (13, 521 + e, 150, 28), fell (23), col (T().text2), Just::centred); text (g, "Bass", R (170, 521 + e, 150, 28), fell (23), col (T().text2), Just::centred);
                const int l = h.layer, f = h.focusFx;
                g.setColour (f >= 0 ? tinted (kFxTint[f]) : slotPage (l)); g.fillEllipse (R (8, 8).withCentre ({ 341, 409 + e }));
                if (f >= 0) text (g, kEffect[f], R (352, 398 + e, 180, 22), fell (19), ink);
                else { const Str t = used (h, l) ? Str (l + 1) + " " + engineWord (h, l) + ", " + (roleOf (h, l) == "hit" ? Str ("the hit") : roleOf (h, l)) : Str (l + 1) + " Empty"; text (g, t, R (352, 398 + e, 248, 22), named (t, 248, 19), ink); }
                if (f < 0 && ! used (h, l)) text (g, "Nothing in this layer yet.", R (327, 500 + e, 470, 20), plex (12), muted, Just::centred);
                text (g, "Effects", R (816, 397 + e, 90, 22), fell (17), ink); text (g, "Macros", R (1089, 397 + e, 120, 22), fell (17), ink);
                text (g, "Takes", R (23, 713 + e, 56, 22), fell (19), ink); text (g, "8 performances of the whole event", R (78, 716 + e, 180, 18), plex (10.5f), muted);
                text (g, "How far", R (260, 715 + e, 44, 18), plex (11.5f), col (T().text2)); text (g, Str (juce::roundToInt (h.st().vary.reach)) + " %", R (408, 715 + e, 40, 18), mono (11), ink); text (g, "Keep", R (450, 715 + e, 30, 18), plex (11.5f), muted);
                text (g, "Deliver", R (865, 713 + e, 76, 22), fell (19), ink);
            }
            // a dial of the chosen layer: four across, two down, each with what moves it
            void knob (int i, int c, const Str& name, Col colour, const DialInfo* di = nullptr)
            {
                const float e = extra(), cx = 386.0f + 117.3f * (float) (i % 4), cy = 494.0f + 101.0f * (float) (i / 4) + e;
                if (const int amt = h.p.desk.playAmt; amt > 0) { put<AmountKnob> (R (cx - 46, cy - 34, 92, 80), amt, c, name, colour); return; }
                auto& d = put<Dial> (R (cx - 46, cy - 34, 92, 86), c, name, colour, di); d.rad = 27; d.numSize = 12; d.nameSize = 12.5f; d.setTitle (name);
                put<ModChip> (R (cx - 27, cy + 53, 54, 12), c);
            }
            // a bare panel to stand one of SPIRITS' pictures in
            void picture (R r, std::function<void (Panel&)> make_) { auto& p = put<Panel> (r, std::vector<Panel::Tab> { { "", col (T().value) } }, std::function<void (Panel&, int)> ([make_] (Panel& q, int) { make_ (q); })); p.bare = true; p.make(); }
            void layerPanel (int l)
            {
                Host* H = &h; const float e = extra(); const int en = h.engineOf (l); const int view = juce::jlimit (0, 2, h.p.desk.view);
                auto& title = button (R (348, 398 + e, 250, 22), "", [this, H] { openEnginePicker (*H, *this, H->layer); }, "Click to change this layer's engine."); title.flat = true; title.icon = [] (G&, R, Col) {};
                if (en >= kEngines) { button (R (462, 532 + e, 200, 34), "+ Choose an engine", [this, H] { openEnginePicker (*H, *this, H->layer); }); return; }
                put<ModulePill> (R (609, 398 + e, 180, 22), l, -1);
                juce::StringArray items; int c = 0; bool redial = false;
                if (model (l, items, c, redial)) { auto& m = put<Menu> (R (335, 425 + e, 128, 21), items, [H, c] { return H->geti (c); }, [H, c, l, redial] (int v) { if (H->engineOf (l) == eFlame) pickAlgorithm (*H, l, v); else H->change (c, (float) v); if (redial) { const int en2 = H->engineOf (l); for (int d = 0; d < kDials; ++d) { const auto& i = dialInfo (en2, d, v); H->change (layerP (l, d), unwarp (i.def, i.lo, i.hi, i.centre)); } } H->audition(); H->remake(); }); m.colour = col (T().text); }
                auto& sv = put<Seg> (R (528, 425 + e, 154, 21), juce::StringArray { "Dials", "Toy", "Inside" }, std::function<int()> ([H] { return juce::jlimit (0, 2, H->p.desk.view); }), std::function<void (int)> ([H] (int v) { H->p.desk.view = v; H->remake(); })); sv.tip = "The dials, the engine as a toy to drag, or what happens inside it.";
                button (R (686, 425 + e, 40, 21), "Roll", [this] { roll(); }, "New values for this layer's six source dials.");
                button (R (729, 425 + e, 60, 21), "Spirits >", [H] { H->goTo (0); }, "All of this layer's settings.");
                if (view == 1) { auto& toy = put<BigToy> (R (335, 452 + e, 454, 218), l); toy.corner = true; }
                else if (view == 2) picture (R (335, 452 + e, 454, 218), [l] (Panel& p) { mainInsideView (p, p.getLocalBounds().toFloat(), l); });
                else
                {
                    const Col own = slotPage (l);
                    for (int i = 0; i < 6; ++i) { const DialInfo* di = &dialInfo (en, i, h.mode (l)); knob (i, layerP (l, i), di->name, own, di); }
                    knob (6, layerP (l, lLevel), "Level", own);
                    const bool sync = h.on (layerS (l, sAmpSync)); knob (7, layerS (l, sDelay), "Delay", own);
                    if (h.p.desk.playAmt == 0) for (auto it = focus.rbegin(); it != focus.rend(); ++it) if (auto* d = dynamic_cast<Dial*> (it->get())) { d->num = [sync] (float v) { return sync ? Str (v, 2) + " b" : v < 1 ? Str (juce::roundToInt (v * 1000)) + " ms" : Str (v, 2) + " s"; }; break; }
                }
                {   // "Play amount": the eight dials set how far playing moves them
                    static const int from[4] = { mVel, mPress, mSlide, mWheel }; const bool on = h.p.desk.playAmt > 0;
                    toggle (R (430, 678 + e, 92, 18), "Play amount", [H] { H->p.desk.playAmt = H->p.desk.playAmt > 0 ? 0 : (int) mVel; H->p.desk.view = 0; H->remake(); }, [H] { return H->p.desk.playAmt > 0; }, "Turn the eight dials into depth settings: how far your playing moves each one.");
                    if (on) { auto& q = put<Seg> (R (528, 678 + e, 192, 18), juce::StringArray { "Velocity", "Press", "Slide", "Wheel" }, std::function<int()> ([H] { for (int i = 0; i < 4; ++i) if (from[i] == H->p.desk.playAmt) return i; return 0; }), std::function<void (int)> ([H] (int v) { H->p.desk.playAmt = from[juce::jlimit (0, 3, v)]; H->remake(); })); q.tip = "Which way of playing you are setting."; }
                }
                auto& md = toggle (R (335, 678 + e, 92, 18), "Modulators", [H] { H->p.desk.drawer = H->p.desk.drawer == 5 ? 0 : 5; H->remake(); }, [H] { return H->p.desk.drawer == 5; }, "The modulators as cells: drag one onto a dial."); md.px = 10.5f;
            }
            void buildFocus()
            {
                focus.clear(); shownLayer = h.layer; shownEngine = h.engineOf (h.layer); shownWay = way(); shownFx = h.focusFx;
                if (h.p.desk.lane > 0) return;      // the lanes take this room
                into = &focus;
                if (h.focusFx >= 0) effectPanel (h.focusFx); else layerPanel (h.layer);
                into = &dyn; for (auto& c : focus) c->tick();
            }
            // the model or material of an engine, where it has one: what the pill at the head of the layer offers
            bool model (int l, juce::StringArray& items, int& c, bool& redial) const
            {
                redial = false; const int e = h.engineOf (l); c = layerS (l, sOpt);
                switch (e)
                {
                    case eRelic: items = { "Gilded", "Tapestry", "Voice", "Mirror" }; return true;
                    case eCodex: for (int i = 0; i < SpiritCodex::kTables; ++i) items.add (SpiritCodex::tableName (i)); items.add (SpiritCodex::tableName (SpiritCodex::kDrawn)); items.add (SpiritCodex::tableName (SpiritCodex::kFromSound)); return true;
                    case eDust: items = { "Position", "Random", "Note" }; return true;
                    case eIron: c = layerS (l, sOpt + 1); items = list (kIronMaterial, kIronMaterials); return true;
                    case eStrings: items = { "Plucked", "Bowed" }; redial = true; return true;
                    case eBreath: items = { "Reed", "Lips", "Flute" }; redial = true; return true;
                    case eChoir: c = layerS (l, sOpt + 1); items = { "From I", "From E", "From A", "From O", "From U" }; return true;
                    case eFlame: for (int i = 0; i < SpiritFlame::kAlgos; ++i) items.add ("Algorithm " + Str (i + 1)); return true;
                    case eWitness: c = layerS (l, sOpt + 1); items = { "Forward", "Reverse", "Ping-pong" }; return true;
                    case eLegion: for (int i = 0; i < kModels; ++i) items.add (kModel[i].name); return true;
                    default: return false;
                }
            }
            void roll()      // the layer's six source dials, anew; locked ones stay
            {
                const int l = h.layer; if (! used (h, l)) return; auto& r = juce::Random::getSystemRandom(); if (h.grain != nullptr) h.grain->ask (l);
                for (int d = 0; d < 6; ++d) { const int c = layerP (l, d); if (h.st().locked (c)) continue; h.change (c, valueOf (control (c), 0.12f + 0.76f * r.nextFloat())); }
                h.p.nameStep ("Roll"); h.audition(); h.status = "New dials for " + h.nodeName (l) + ". Undo brings the old ones back.";
            }
            void effectPanel (int f)
            {
                Host* H = &h; const float e = extra(); const Col own = tinted (kFxTint[f]);
                toggle (R (540, 398 + e, 52, 22), "On", [H, f] { const bool was_ = H->on (fxOn (f)); H->change (fxOn (f), was_ ? 0.0f : 1.0f); H->remake(); }, [H, f] { return H->on (fxOn (f)); }, "This effect in or out of the chain.");
                button (R (652, 425 + e, 62, 21), "< Layer", [H] { H->focusFx = -1; H->remake(); }, "Back to the chosen layer's dials.");
                button (R (718, 425 + e, 71, 21), "Crypt >", [H, f] { cryptShow (f); H->goTo (2); H->remake(); }, "Every control of this effect, and its graphs.");
                auto& toy = put<BigToy> (R (335, 612 + e, 454, 84), 0, f); toy.corner = true;
                const bool three = f == xComp && h.geti (fxS (xComp, vB)) != 0; const R tat (335, 425 + e, 170.0f, 21);
                if (f == xComp) toggle (R (510, 425 + e, 58, 21), "3 bands", [H, three] { H->change (fxS (xComp, vB), three ? 0.0f : 1.0f); H->remake(); }, [three] { return three; }, "Low, mid and high each compressed and driven by themselves.");
                auto choose = [this, H, f, tat] (juce::StringArray items, const Str& tip) { auto& m = put<Menu> (tat, std::move (items), [H, f] { return H->geti (fxS (f, vA)); }, [H, f] (int v) { H->change (fxS (f, vA), (float) v); H->audition(); }); m.ctl = fxS (f, vA); m.tip = tip; };
                auto press = [this, H, f, tat] (const char* name) { toggle (tat.withWidth (90), name, [H, f] { H->change (fxS (f, vA), H->on (fxS (f, vA)) ? 0.0f : 1.0f); }, [H, f] { return H->on (fxS (f, vA)); }, {}); };
                switch (f)
                {
                    case xDrive: choose ({ "Tape", "Tube", "Transformer", "Soft clip", "Hard clip", "Diode", "Fold", "Rectify", "Fuzz", "Crush" }, "Which kind of drive."); break;
                    case xChorus: choose ({ "Ensemble", "Flanger", "Comb" }, "Which kind."); break;
                    case xTransient: choose ({ "Full range", "Lows", "Mids", "Highs" }, "Which part it shapes."); break;
                    case xDelay: { juce::StringArray ks { "Clean", "Tape", "Dark", "Crushed" }; for (const char* s : fx::kStoneName) ks.add (s); choose (ks, "How the echoes sound. Stones: sixteen echoes after Hailstone, two of line 1's times long."); } break;
                    case xReverb: choose ({ "Hall", "Room", "Plate", "Cave", "Spring" }, "The room."); break;
                    case xComp: { juce::StringArray ks { "Key: itself" }; for (int i = 0; i < kLayers; ++i) ks.add ("Key: " + Str (i + 1) + " " + h.layerName (i)); choose (std::move (ks), "What the compressor listens to."); break; }
                    case xTape: press ("Stop now"); break;
                    case xGrain: press ("Freeze"); break;
                    case xAfter: press ("Hold"); break;
                    default: break;
                }
                put<ModulePill> (R (609, 398 + e, 180, 22), -1, f);
                struct Six { int n; int d[8]; const char* name[8]; };
                static const Six six[kFx] = {
                    { 6, { 0, 1, 2, 3, 4, 5 }, { "Drive", "Bias", "Low keep", "Tone", "Output", "Mix" } }, { 6, { 0, 1, 2, 3, 4, 7 }, { "Voices", "Rate", "Depth", "Delay", "Feedback", "Mix" } },
                    { 6, { 0, 1, 3, 2, 4, 5 }, { "Attack", "Sustain", "Drive", "Tilt", "Output", "Mix" } }, { 8, {}, { "Band 1", "Band 2", "Band 3", "Band 4", "Band 5", "Band 6", "Band 7", "Band 8" } },
                    { 6, { 0, 1, 3, 4, 6, 18 }, { "Threshold", "Ratio", "Attack", "Release", "Makeup", "Mix" } }, { 5, { 0, 1, 2, 3, 5 }, { "Stop", "Hold", "Start", "Curve", "Mix" } },
                    { 7, { 12, 13, 14, 15, 16, 17, 18 }, { "Feedback", "Low cut", "High cut", "Ducking", "Waver", "Width", "Mix" } }, { 6, { 0, 1, 2, 3, 4, 5 }, { "Size", "Density", "Scatter", "Octaves", "Reverse", "Mix" } },
                    { 6, { 0, 1, 2, 3, 4, 5 }, { "Fade", "Smear", "Focus", "Bend", "Tilt", "Mix" } }, { 6, { 0, 1, 2, 5, 6, 7 }, { "Size", "Decay", "Pre-delay", "Early", "Motion", "Mix" } } };
                static const Six split { 8, { 9, 12, 15, 18, 10, 13, 16, 6 }, { "Low thresh", "Mid thresh", "High thresh", "Mix", "Low drive", "Mid drive", "High drive", "Makeup" } };
                const auto& k = three ? split : six[f]; const int across = k.n > 6 ? 4 : 3;
                std::vector<int> rest; if (f != xEq) for (int d = 0; d < kFxDials[f]; ++d) { bool seen = false; for (int i = 0; i < k.n; ++i) seen = seen || k.d[i] == d; if (! seen) rest.push_back (d); }
                const bool back = h.p.desk.fxBack != 0;      // every effect has later controls (kFxMore), so every one has a back
                toggle (R (573, 425 + e, 74, 21), back ? "< Front" : "All dials >", [H] { H->p.desk.fxBack ^= 1; H->remake(); }, [back] { return back; }, "Turn the panel over for the rest of this effect's dials.");
                if (back)
                {
                    toy.setVisible (false);
                    const int across7 = f == xEq ? 8 : 7; const float cw = 455.0f / (float) across7;      // the EQ: its eight ranges over its eight thresholds
                    auto cell = [&] (int i) { return R (336 + cw * (float) (i % across7), 455 + e + 72.0f * (float) (i / across7), cw - 1, 62); };
                    auto dial = [&] (int i, int c, const Str& n) { auto& d = put<Dial> (cell (i), c, n, own); d.rad = f == xEq ? 15.0f : 17.0f; d.nameSize = 10.5f; d.numSize = f == xEq ? 9.5f : 10.5f; d.setTitle (n); d.tip = n + "."; };
                    int at = 0;
                    for (const int dd : rest)
                    {
                        const int c = fxP (f, dd); Str n = Str (control (c).name).fromFirstOccurrenceOf (" ", false, false); n = n.substring (0, 1).toUpperCase() + n.substring (1); if (juce::CharacterFunctions::isDigit (n[0])) n = "Tap " + n;
                        dial (at++, c, n);
                    }
                    // the later controls (CabalParams.h, kFxMore)
                    auto flag = [&] (int i, int m, const Str& n, const Str& tip) { const int c = fxM (f, m); toggle (cell (i).withSizeKeepingCentre (cw - 4, 22), n, [H, c] { H->change (c, H->on (c) ? 0.0f : 1.0f); H->audition(); }, [H, c] { return H->on (c); }, tip); };
                    auto sync = [&] (int i, int m, juce::StringArray opts, const Str& tip) { const R q = cell (i); const int c = fxM (f, m); auto& mn = put<Menu> (R (q.getX(), q.getY() + 12, cw - 2, 21), std::move (opts), [H, c] { return H->geti (c); }, [H, c] (int v) { H->change (c, (float) v); H->audition(); }); mn.ctl = c; mn.tip = tip; mn.arrows = false; mn.colour = col (T().text); put<Note> (R (q.getX(), q.getY() + 40, cw - 1, 14), "Sync", 10.5f, col (T().muted), Just::centred, 0); };
                    auto more = [&] (std::initializer_list<const char*> names) { int m = 0; for (const char* n : names) dial (at++, fxM (f, m++), n); };
                    switch (f)
                    {
                        case xDrive: more ({ "Lows", "Mids", "Highs", "Low split", "High split" }); break;
                        case xChorus: sync (at++, 0, list (names::chSync), "Free: the Rate dial. Otherwise one sweep in this much of the song."); break;
                        case xTransient: more ({ "Low atk", "Lo-mid atk", "Hi-mid atk", "High atk", "Low sus", "Lo-mid sus", "Hi-mid sus", "High sus" }); break;
                        case xEq: more ({ "Range 1", "Range 2", "Range 3", "Range 4", "Range 5", "Range 6", "Range 7", "Range 8", "At 1", "At 2", "At 3", "At 4", "At 5", "At 6", "At 7", "At 8" }); break;
                        case xComp: flag (at++, 0, "Auto", "Auto makeup: gives back half of what a full-scale sound would lose."); break;
                        case xTape: more ({ "Spin back" }); break;
                        case xDelay:
                            for (int i = 0; i < 4; ++i) flag (at++, i, "Rev " + Str (i + 1), "Line " + Str (i + 1) + " plays backwards. Stones have no Reverse.");
                            for (int i = 0; i < 4; ++i) dial (at++, fxM (f, 4 + i), "Tone " + Str (i + 1));
                            break;
                        case xGrain: dial (at++, fxM (f, 0), "Pitch"); dial (at++, fxM (f, 1), "Feedback"); sync (at++, 2, list (names::grSync), "Free: the Density dial. Otherwise a grain on every one of these beats."); break;
                        case xAfter: more ({ "Noise" }); break;
                        case xReverb: flag (at++, 0, "Freeze", "Holds the tail as it is."); dial (at++, fxM (f, 1), "Shimmer"); dial (at++, fxM (f, 2), "Ducking"); break;
                        default: break;
                    }
                }
                else for (int i = 0; i < k.n; ++i)
                {
                    const float w = 462.0f / (float) across, cx = 331 + w * ((float) (i % across) + 0.5f), cy = e + 488 + 76.0f * (float) (i / across); const int c = f == xEq ? eqBand (i, 1) : fxP (f, k.d[i]);
                    auto& d = put<Dial> (R (cx - 46, cy - 32, 92, 82), c, k.name[i], own); d.rad = 23; d.nameSize = 11.5f; d.numSize = 11; d.setTitle (k.name[i]); d.tip = Str (k.name[i]) + ".";
                }
            }
            void modPop()
            {
                const float e = extra(); const R at (21, 648 + e, 1235, 56); put<Drawer> (at, "", 4);
                const auto all = stripSources(); const float one = 1193.0f / (float) all.size(); for (size_t i = 0; i < all.size(); ++i) { auto u = sourceCell (h, all[i]); u->setBounds (R (29 + one * (float) i, 658 + e, one - 2, 36).toNearestInt()); addAndMakeVisible (*u); pop.push_back (std::move (u)); }
            }
            void buildPop()      // the modulators' strip, the one thing still opened over the page
            {
                pop.clear(); shownDrawer = h.p.desk.drawer; if (shownDrawer != 5) return; into = &pop; modPop();
                button (R (pop.front()->getRight() - 32.0f, pop.front()->getY() + 17.0f, 22, 22), "x", [this] { h.p.desk.drawer = 0; h.remake(); }, "Close. Escape does the same.");
                into = &dyn; for (auto& c : pop) c->tick();
            }
            void moveStrip (float e)
            {
                Host* H = &h; const float top = 390 + e; const R area (13, top, 1254, 313);
                auto& strip = put<MoveStrip> (area, *screen);
                static const char* const name[6] = { "Pitch", "Level", "Lane 1", "Lane 2", "Lane 3", "Lane 4" };
                for (int i = 0; i < 6; ++i) toggle (R (area.getX() + 10 + 62.0f * (float) (i % 3), top + 32 + 25.0f * (float) (i / 3), 60, 22), name[i], [H, i] { H->p.desk.lane = i + 1; H->remake(); }, [H, i] { return H->p.desk.lane == i + 1; }, i < 2 ? "Draw the whole sound's " + Str (name[i]).toLowerCase() + " over time." : "A line that moves any dials you send it to.");
                if (strip.n >= 2) button (R (area.getX() + 10, top + 88, 184, 22), "Send it to a dial...", [this, H, n = strip.n] { pickDest (*H, *this, [H, n] (int d) { H->connect (mGest1 + n - 2, d); H->remake(); }); }, "Which dial this line moves.");
                button (R (area.getX() + 150, top + 6, 44, 20), "Close", [H] { H->p.desk.lane = 0; H->remake(); }, "Back to the sound. What is drawn keeps playing.");
            }
            void build()
            {
                if (getHeight() < 100) return; builtH = getHeight(); const float e = extra(); pop.clear(); focus.clear(); dyn.clear(); into = &dyn;
                Host* H = &h;
                screen = &put<Screen> (R (13, 95, 1253, 290 + e)); screen->extra = e;
                // ---- the toolbar above the timeline
                auto& save = button (R (32, 74, 44, 22), "Save", [H] { H->goTo (5); juce::Component::SafePointer<juce::Component> root (H->root); juce::MessageManager::callAsync ([root] { if (auto* w = dynamic_cast<Window*> (root.getComponent())) if (auto* q = dynamic_cast<Panel*> (w->page[5]->parts[2].get())) q->open (5); }); H->status = "Give the sound a name and save it."; }, "Save the sound as a preset of your own."); juce::ignoreUnused (save);
                for (int i = 0; i < 2; ++i) { auto& u = button (R (80.0f + 27.0f * (float) i, 74, 25, 22), i == 0 ? "Undo" : "Redo", [H, i] { if (auto* w = dynamic_cast<Window*> (H->root)) w->step (i == 0); }, i == 0 ? "Undo the last change." : "Redo what was undone."); u.enabled = [H, i] { return i == 0 ? H->p.canUndo() : H->p.canRedo(); }; u.icon = [i] (G& g, R r, Col k) { const float d = i == 0 ? 1.0f : -1.0f, x = r.getCentreX(), y = r.getCentreY(); juce::Path p; p.addCentredArc (x, y + 1, 5, 4.5f, 0, -1.6f, 1.8f, true); g.setColour (k); g.strokePath (p, juce::PathStrokeType (1.4f)); juce::Path t; t.addTriangle (x - d * 8, y + 1, x - d * 2, y + 1, x - d * 5, y + 5); if (i != 0) { t.clear(); t.addTriangle (x - 8, y + 1, x - 2, y + 1, x - 5, y + 5); } g.fillPath (t); }; }
                auto& ab = toggle (R (135, 74, 36, 22), "A / B", [H] { H->p.switchSide(); H->status = H->p.side() == 0 ? "This is A." : "This is B."; }, [H] { return H->p.side() == 1; }, "Two versions of the whole sound: click to change to the other. B starts as a copy of A."); ab.icon = [H] (G& g, R r, Col k) { ui::text (g, H->p.side() == 0 ? "A" : "B", r, plex (11.5f, 2), k, Just::centred); };
                toggle (R (190, 74, 44, 22), "Loop", [H] { H->p.desk.loop = ! H->p.desk.loop; if (H->p.desk.loop) H->p.desk.autoFire = false; H->status = H->p.desk.loop ? "Looping: the sound starts again when it ends." : "Loop is off."; }, [H] { return H->p.desk.loop; }, "Plays the sound again and again.");
                toggle (R (238, 74, 68, 22), "Auto 3 / s", [H] { H->p.desk.autoFire = ! H->p.desk.autoFire; if (H->p.desk.autoFire) H->p.desk.loop = false; else H->p.playGesture (false); }, [H] { return H->p.desk.autoFire; }, "Plays the sound three times a second, as a game would fire it.");
                button (R (310, 74, 86, 22), "On play...", [H]
                {
                    juce::PopupMenu m;
                    m.addItem ("Hear changes: play a new preset, engine or roll at once", true, prefs::hearChanges(), [H] { prefs::setHearChanges (! prefs::hearChanges()); H->status = prefs::hearChanges() ? "A new preset, engine or roll is played at once." : "Changes are no longer played: press Play."; });
                    m.addItem ("New take each time: every play draws its random values anew", true, ! H->on (glob (uSameRandom)), [H] { H->change (glob (uSameRandom), H->on (glob (uSameRandom)) ? 0.0f : 1.0f); });
                    m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (H->root).withMousePosition());
                }, "What happens when the sound plays.");
                auto& ig = put<Note> (R (416, 76, 62, 18), "In Game", 13.0f, col (T().muted), Just::centredRight, 0); ig.f = fell (13.5f);
                toggle (R (486, 74, 92, 22), "Behind a wall", [H] { H->p.behindWall = ! H->p.behindWall.load(); }, [H] { return H->p.behindWall.load(); }, "Listen as through a wall. Only what you hear: renders and exports are not changed.");
                toggle (R (582, 74, 46, 22), "Mono", [H] { H->p.inMono = ! H->p.inMono.load(); }, [H] { return H->p.inMono.load(); }, "Listen in mono. Only what you hear: renders and exports are not changed.");
                toggle (R (632, 74, 92, 22), "Small speaker", [H] { H->p.smallSpeaker = ! H->p.smallSpeaker.load(); }, [H] { return H->p.smallSpeaker.load(); }, "Listen as from a phone. Only what you hear: renders and exports are not changed.");
                toggle (R (898, 74, 42, 22), "Keys", [H] { if (auto* w = dynamic_cast<Window*> (H->root)) { if (w->picker != nullptr && H->p.desk.keys) { w->picker.reset(); H->p.desk.keys = false; return; } openKeys (*H); H->p.desk.keys = true; } }, [H] { auto* w = dynamic_cast<Window*> (H->root); return w != nullptr && w->picker != nullptr && H->p.desk.keys; }, "A keyboard to play the sound.");
                toggle (R (944, 74, 54, 22), "View...", [H]
                {
                    juce::PopupMenu m;
                    m.addItem ("Lanes: draw pitch, level and four moving lines", true, H->p.desk.lane > 0, [H] { H->p.desk.lane = H->p.desk.lane > 0 ? 0 : 1; H->remake(); });
                    m.addItem ("Taller window: more room for the timeline", true, H->p.desk.tall, [H] { if (auto* w = dynamic_cast<Window*> (H->root)) { juce::Component::SafePointer<juce::Component> root (w); juce::MessageManager::callAsync ([root, tall = ! H->p.desk.tall] { if (auto* q = dynamic_cast<Window*> (root.getComponent())) q->setTall (tall); }); } });
                    m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (H->root).withMousePosition());
                }, [H] { return H->p.desk.lane > 0; }, "Lanes and window height.");
                button (R (1002, 74, 64, 22), "Swell...", [H] { openSwell (*H); }, "A swell made from this sound's own hit, rising into it.");
                button (R (1070, 74, 84, 22), "Dice...", [H] { openComposer (*H); }, "Roll parts of this sound as far as you like, or compose a new one.");
                auto& dw = put<DragButton> (R (1158, 74, 86, 22), "Drag WAV", [H]
                {
                    auto& w = H->p.shop(); if (w.all.files.empty() || ! w.allIsNew()) { H->status = "Still listening to the sound: try again in a moment."; if (! w.all.working) w.renderAll(); return juce::StringArray(); }
                    const auto f = w.format; std::vector<FileItem> one { { Shop::eventName (w.name()), w.all.files[0].clip } }; Str why; const auto got = writeFiles (one, f.place(), f, nullptr, why); if (got.isEmpty()) H->status = why; return got;
                }); dw.tip = "Drag the whole sound out as one file."; dw.px = 11.5f;
                {   // the other rooms, over the page
                    const struct { float x, w; const char* n; int page; const char* tip; } room[4] = { { 728, 36, "Ties", 1, "How the layers move each other." }, { 767, 42, "Crypt", 2, "The effects in full." }, { 812, 46, "Forces", 3, "The modulators, macros and what they move." }, { 861, 34, "Rites", 4, "The gesture, the keys and the players." } };
                    for (const auto& q : room) button (R (q.x, 74, q.w, 22), q.n, [H, to = q.page] { H->goTo (to); }, q.tip);
                }
                auto& fps = put<Menu> (R (28, 132, 76, 20), juce::StringArray { "sec", "30 fps", "60 fps" }, [H] { return H->p.desk.unit; }, [H] (int v) { H->p.desk.unit = v; }); fps.arrows = false; fps.colour = col (T().text); fps.tip = "The ruler in seconds or in frames.";
                for (int l = 0; l < kLayers; ++l) tile[(size_t) l] = &put<LayerTile> (R (21.5f + 154.7f * (float) l, 316 + e, 150, 62), l);

                // ---- Epic and Bass
                auto big = [this, e] (float cx, int c, const Str& n, std::uint32_t tint) { auto& d = put<Dial> (R (cx - 70, 397 + e, 140, 130), c, n, col (tint)); d.lift = 14; d.heated = c == glob (uEpic) ? 1 : 2; d.rad = 44; d.numSize = 21; d.named_ = false; d.dragPx = 250; d.num = [] (float v) { return Str (juce::roundToInt (v)); }; d.setTitle (n); d.tip = n + "."; };
                big (88, glob (uEpic), "Epic", T().accent); big (245, glob (uBass), "Bass", 0x5ea2e8);
                const struct { int c; const char* n; } ep[3] = { { uTailTime, "Scale" }, { uTail, "Tail" }, { uWidth, "Width" } }, bs[3] = { { uSubDrop, "Drop" }, { uSubGrit, "Grit" }, { uSubDecay, "Length" } };
                for (int i = 0; i < 3; ++i) { slider (R (21, 560 + e + 30.0f * (float) i, 134, 19), glob (ep[i].c), ep[i].n, 40, T().accent); slider (R (178, 560 + e + 30.0f * (float) i, 134, 19), glob (bs[i].c), bs[i].n, 44, 0x5ea2e8); }
                put<Num> (R (21, 656 + e, 134, 17), glob (uClip), "Clip", col (T().value)); put<Num> (R (178, 656 + e, 134, 17), glob (uPunch), "Punch", col (T().value)); put<Num> (R (178, 677 + e, 134, 17), glob (uSubTune), "Tune", col (T().value));

                // ---- effects: a click on one puts it in the middle panel
                toggle (R (912, 396 + e, 84, 22), "Bypass all", [H] { H->edit ([] (State& s) { s.fxBypass = ! s.fxBypass; }); H->remake(); }, [H] { return H->st().fxBypass; }, "The whole effect chain off and on.");
                button (R (1000, 396 + e, 62, 22), "Crypt >", [H] { H->goTo (2); }, "Every effect's controls.");
                { static const int order[10] = { xDrive, xTransient, xComp, xDelay, xAfter, xChorus, xEq, xTape, xGrain, xReverb }; for (int i = 0; i < 10; ++i) put<FxTile> (R (i < 5 ? 810.0f : 939.0f, 424.0f + e + 34.0f * (float) (i % 5), 126, 31), order[i]); }
                slider (R (810, 604 + e, 124, 18), pSendA, "Send A", 40, T().value); slider (R (810, 628 + e, 124, 18), pSendB, "Send B", 40, T().value); slider (R (810, 652 + e, 124, 18), pFxMix, "Mix", 40, T().value);
                slider (R (940, 604 + e, 124, 18), glob (uRoom), "Room", 38, T().value); slider (R (940, 628 + e, 124, 18), glob (uWidth), "Width", 38, T().value);

                // ---- macros
                for (int m = 0; m < 8; ++m) { const auto& nm = h.st().macroName[(size_t) m]; const Str n = nm[0] ? Str (nm.data()) : Str (control (pMacros + m).name).fromLastOccurrenceOf (" ", false, false); put<MacroSlider> (R (1085, 423.0f + e + 31.0f * (float) m, 174, 27), pMacros + m, n, col (T().value)); }
                button (R (1085, 675 + e, 174, 20), "What they move: Forces >", [H] { H->goTo (3); }, "What each macro moves.");

                // ---- takes
                auto reach = [H] (float n) { H->edit ([n] (State& s) { s.vary.reach = std::round (n * 100); }); H->p.shop().reach = n; };
                put<Bar> (R (304, 716 + e, 100, 16), "How far the takes go from the sound", [H] { return H->st().vary.reach * 0.01f; }, [this, reach] (float n) { reach (n); repaint (400, 700 + (int) extra(), 60, 40); });
                toggle (R (482, 713 + e, 70, 21), "Hit frame", [H] { H->edit ([] (State& s) { s.vary.hitFrame = ! s.vary.hitFrame; }); }, [H] { return H->st().vary.hitFrame; }, "Every take keeps each layer's start, so the hit lands on the same frame.");
                toggle (R (556, 713 + e, 64, 21), "Timing", [H] { H->edit ([] (State& s) { s.vary.time = ! s.vary.time; }); }, [H] { return ! H->st().vary.time; }, "On: the takes keep the envelopes' times.");
                toggle (R (624, 713 + e, 52, 21), "Pitch", [H] { H->edit ([] (State& s) { s.vary.pitch = ! s.vary.pitch; }); }, [H] { return ! H->st().vary.pitch; }, "On: the takes keep the pitch.");
                auto& lk = button (R (680, 713 + e, 76, 21), "Lock parts", [this, H]
                {
                    juce::PopupMenu m; m.addSectionHeader ("Takes and rolls leave these alone"); for (int g = 0; g < kLockGroups; ++g) m.addItem (vary::kGroupName[g], true, H->st().lockedGroup (g), [H, g] { H->edit ([g] (State& s) { s.lockGroups ^= 1u << g; }); });
                    m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (H->root).withTargetScreenArea (localAreaToGlobal (juce::Rectangle<int> (680, 734 + (int) extra(), 76, 2))));
                }); lk.on = [H] { return H->st().lockGroups != 0; };
                button (R (760, 713 + e, 46, 21), "New", [this, H]
                {
                    H->edit ([] (State& s) { s.vary.count = 8; s.vary.seed = (std::uint32_t) juce::Random::getSystemRandom().nextInt (999999) + 1; s.vary.turn = {}; }); H->p.shop().makeSet(); H->status = "Making eight takes."; repaint();
                }, "Eight new takes of this sound.").primary = true;
                button (R (809, 713 + e, 30, 21), "...", [H] { H->goTo (5); juce::Component::SafePointer<juce::Component> root (H->root); juce::MessageManager::callAsync ([root] { if (auto* w = dynamic_cast<Window*> (root.getComponent())) if (auto* q = dynamic_cast<Panel*> (w->page[5]->parts[1].get())) q->open (3); }); }, "All the settings of the takes, in Grimoire.");
                for (int i = 0; i < 8; ++i) put<TakeCell> (R (20.0f + 102.6f * (float) i, 737 + e, 100, 58), i);
                // ---- deliver
                put<NameField> (R (944, 714 + e, 314, 20));
                auto fmt = [H] () -> Format& { return H->p.shop().format; };
                static const char* const rates[4] = { "44.1", "48", "88.2", "96" }; static const char* const bits[3] = { "16", "24", "32f" };
                auto& rb = button (R (864, 739 + e, 68, 20), "", [this, H, fmt]
                {
                    juce::PopupMenu m; m.addSectionHeader ("Sample rate"); for (int i = 0; i < 4; ++i) m.addItem (Str (rates[i]) + " kHz", true, fmt().rate == i, [fmt, i] { fmt().rate = i; fmt().save(); });
                    m.addSectionHeader ("Bits"); for (int i = 0; i < 3; ++i) m.addItem (bits[i], true, fmt().bits == i, [fmt, i] { fmt().bits = i; fmt().save(); });
                    m.addSectionHeader ("File"); for (int i = 0; i < 3; ++i) m.addItem (i == 0 ? "WAV" : i == 1 ? "AIFF" : "FLAC", true, fmt().type == i, [fmt, i] { fmt().type = i; fmt().save(); });
                    m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (H->root).withTargetScreenArea (localAreaToGlobal (juce::Rectangle<int> (864, 760 + (int) extra(), 68, 2))));
                }, "Sample rate, bits and file type."); rb.icon = [fmt] (G& g, R r, Col k) { ui::text (g, Str (rates[fmt().rate]) + " k / " + bits[fmt().bits], r, plex (11, 1), k, Just::centred); };
                const struct { float x, w; const char* n; int v; } ch[3] = { { 935, 44, "Mono", 0 }, { 982, 50, "Stereo", 1 }, { 1035, 34, "7.1", 2 } };
                for (const auto& c : ch) toggle (R (c.x, 739 + e, c.w, 20), c.n, [fmt, v = c.v] { fmt().channels = v; fmt().save(); }, [fmt, v = c.v] { return fmt().channels == v; }, "The channels of the files.");
                toggle (R (1072, 739 + e, 68, 20), "Wwise list", [fmt] { fmt().wwise = ! fmt().wwise; fmt().save(); }, [fmt] { return fmt().wwise; }, "Writes a tab-delimited import list for Wwise with the set.");
                toggle (R (1143, 739 + e, 44, 20), "FMOD", [fmt] { fmt().fmod = ! fmt().fmod; fmt().save(); }, [fmt] { return fmt().fmod; }, "Writes a list of the files and their hit for FMOD with the set.");
                toggle (R (1190, 739 + e, 70, 20), "Hit marker", [fmt] { fmt().hitMark = ! fmt().hitMark; fmt().save(); }, [fmt] { return fmt().hitMark; }, "A cue at the hit in WAV files. Takes made while this was on carry it.");
                auto& ex = button (R (864, 763 + e, 146, 31), "", [H]
                {
                    auto& w = H->p.shop(); const auto items = w.setFiles (true, w.format.pattern); if (items.empty()) { H->status = w.setLeft > 0 ? "The takes are still being made." : "Press New first: there are no takes to export."; return; }
                    const auto f = w.format; const auto folder = f.place(); const Str event = Shop::eventName (w.name()); const auto hits = hitsOf (items, hitSec (*H)); auto* p = &H->p;
                    w.saveFiles (items, folder, f, [p, f, folder, event, hits] (juce::StringArray got, Str why) { if (got.isEmpty()) { p->tell (why); return; } const auto lists = writeLists (got, f, folder, event, hits); p->tell (Str (got.size()) + " files" + (lists.isEmpty() ? Str() : " and " + Str (lists.size()) + (lists.size() == 1 ? " list" : " lists")) + " written to " + folder.getFullPathName() + "."); });
                }, "Writes the starred takes, or all of them, to the folder.");
                ex.icon = [H] (G& g, R r, Col k) { int n = (int) H->p.shop().setFiles (true).size(); ui::text (g, n > 0 ? "Export " + Str (n) + (n == 1 ? " File" : " Files") : Str ("Export Files"), r, fell (17), k, Just::centred); };
                auto& ds = put<DragButton> (R (1014, 763 + e, 80, 31), "Drag the Set", [H]
                {
                    auto& w = H->p.shop(); const auto items = w.setFiles (true, w.format.pattern); if (items.empty()) { H->status = "Press New first: there are no takes to drag."; return juce::StringArray(); }
                    const auto f = w.format; Str why; auto got = writeFiles (items, f.place(), f, nullptr, why); if (got.isEmpty()) { H->status = why; return got; } got.addArray (writeLists (got, f, f.place(), Shop::eventName (w.name()), hitsOf (items, hitSec (*H)))); return got;
                }); ds.fellFace = true; ds.px = 13;
                auto& fo = button (R (1098, 763 + e, 92, 31), "", [this, H, fmt]
                {
                    juce::PopupMenu m; m.addSectionHeader (fmt().place().getFullPathName()); m.addItem ("Choose a folder...", [H, fmt] { chooseFolder (*H, [fmt] (juce::File f) { fmt().folder = f.getFullPathName(); fmt().save(); }); }); m.addItem ("Open the folder", [fmt] { const auto f = fmt().place(); f.createDirectory(); f.revealToUser(); });
                    m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (H->root).withTargetScreenArea (localAreaToGlobal (juce::Rectangle<int> (1098, 795 + (int) extra(), 92, 2))));
                }, "Where the files are written."); fo.icon = [fmt] (G& g, R r, Col k) { const Str n = fmt().place().getFileName(); ui::text (g, ".../" + n + "  v", r.reduced (5, 0), plex (11, 1), k, Just::centred); };
                button (R (1193, 763 + e, 68, 31), "Render...", [H] { openRender (*H); }, "Render to a file: notes, loops, stems and chords.");

                if (h.p.desk.lane > 0) moveStrip (e);      // last: it lies over the middle panels
                for (auto& c : dyn) c->tick(); buildFocus(); buildPop();
            }
            void tick() override
            {
                if (dyn.empty() || getHeight() != builtH) build();
                if (h.layer != shownLayer || h.engineOf (h.layer) != shownEngine || h.focusFx != shownFx || way() != shownWay) { buildFocus(); buildPop(); repaint(); } else if (h.p.desk.drawer != shownDrawer) buildPop();
                for (auto& c : dyn) c->tick(); for (auto& c : focus) c->tick(); for (auto& c : pop) c->tick();
                const auto now = stir (stir (0, h.st().vary.reach), (float) roleOf (h, h.layer).hashCode()); if (now != drawn) { drawn = now; repaint (320, 390 + (int) extra(), 480, 40); repaint (0, 705 + (int) extra(), 460, 34); }
            }
            std::uint64_t drawn = 0;
        };
    }

    std::unique_ptr<Page> makeMain (Host& h) { return std::make_unique<Main> (h); }
    int mainLayerAt (Page& page, int x, int y)
    {
        if (auto* m = dynamic_cast<Main*> (&page)) for (int l = 0; l < kLayers; ++l) if (m->tile[(size_t) l] != nullptr && m->tile[(size_t) l]->getBounds().contains (x, y)) return l;
        return -1;
    }
}
