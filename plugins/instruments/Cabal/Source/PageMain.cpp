// Cabal: MAIN, the first page (docs/cabal/onescreen). The whole sound on one screen: the eight layers over time with their toys, Epic and Bass,
// the chosen layer or effect with its toy and dials, the effects, the macros, the modulators to drag from, takes and delivery. Everything here moves controls and state the other pages also show.
#include "CabalEditor.h"
#include "CabalCompose.h"
#include "CabalSwell.h"
#include "CabalMarks.h"
#include "CabalToys.h"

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

        //====================================================================== the dark screen: flags, frames, the whole sound and the layers as shapes
        struct Screen : Ctl
        {
            explicit Screen (Host& x) : Ctl (x) { setOpaque (true); setTitle ("Timing"); setWantsKeyboardFocus (true); tip = "Drag a shape to move its start, its right end for its length. Drag HIT to move the hit and what follows."; }
            float extra = 0, range = 1, step = 0.1f; std::array<Span, kLayers> span; float hit = 0, swing = -1, settle = 0; juce::Image ground; std::uint64_t key = 0; ClipPtr clip; std::vector<float> peak, low; float headAt = -1;
            int grab = -1, grabFlag = -1, hoverL = -1; bool stretch = false, moved = false; float start0 = 0, at0 = 0; std::array<float, kLayers> delay0 {}; std::array<bool, kLayers> moving {};
            static constexpr float x0 = 179, x1 = 1237;
            float base() const { return 189 + extra; } float tall() const { return 108 + extra * 0.55f; } float waveMid() const { return 80 + extra * 0.3f; }
            float xOf (float t) const { return x0 + (x1 - x0) * t / juce::jmax (0.01f, range); } float tOf (float x) const { return (x - x0) * range / (x1 - x0); }
            int fps() const { return h.p.desk.unit == 1 ? 30 : h.p.desk.unit == 2 ? 60 : 0; }
            float levelTall (int l) const { return juce::jlimit (0.2f, 1.0f, 1 + h.get (layerP (l, lLevel)) / 30.0f) * tall(); }
            float yAt (int l, float x) const { const auto& s = span[(size_t) l]; const float a = xOf (s.start), b = xOf (s.end); if (s.y.empty() || x < a || x > b || b <= a) return base(); const float v = s.y[(size_t) juce::jlimit (0, (int) s.y.size() - 1, (int) ((x - a) / (b - a) * (float) s.y.size()))]; return base() - levelTall (l) * std::pow (v, 0.55f); }
            void gather()
            {
                hit = hitSec (h); float end = 0.4f; swing = -1;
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
                std::uint64_t k = stir (stir (stir (T().bg, (float) getWidth()), (float) getHeight()), (float) h.p.desk.unit); k = stir (stir (k, keySeconds (h)), h.st().settle); k = stir (k, (float) h.layer); k = stir (stir (k, h.st().gesture.on ? 1.0f : 0.0f), h.st().gesture.exact ? 1.0f + (float) h.st().gesture.ends : 0.0f); k = stir (k, (float) h.p.tempo()); k = stir (k, range);
                for (int l = 0; l < kLayers; ++l) { k = stir (k, (float) h.engineOf (l)); if (! used (h, l)) continue; for (int c : { layerS (l, sDelay), layerS (l, sHold), layerS (l, sCurve), layerS (l, sAmpSync), layerS (l, sFromDelay), layerP (l, lA), layerP (l, lD), layerP (l, lS), layerP (l, lR), layerP (l, lLevel), layerP (l, lMute), layerP (l, lSolo), layerP (l, lOct) }) k = stir (k, h.get (c)); }
                return k;
            }
            void listen()      // the picture of everything: the loudest of each millisecond, and of the low end under it
            {
                const auto& w = h.p.shop().all; if (w.files.empty() || w.files[0].clip == clip) return; clip = w.files[0].clip; const auto& c = *clip; const int hop = juce::jmax (1, (int) (c.sr / 1000)); const size_t n = c.size() / (size_t) hop + 1; peak.assign (n, 0); low.assign (n, 0);
                const double k = 1 - std::exp (-6.2831853 * 110.0 / c.sr);
                for (const auto& ch : c.ch) { double a = 0, b = 0; for (size_t i = 0; i < ch.size(); ++i) { a += k * ((double) ch[i] - a); b += k * (a - b); auto& p = peak[i / (size_t) hop]; auto& q = low[i / (size_t) hop]; p = juce::jmax (p, std::abs (ch[i])); q = juce::jmax (q, (float) std::abs (b)); } }
                key = 0;
            }
            void tick() override
            {
                listen(); gather(); const auto k = stamp(); if (k != key) { key = k; ground = {}; repaint(); }
                const float at = h.p.gestureRunning() ? h.p.gestureProgress() : -1.0f; const float now = at < 0 ? -1.0f : xOf (at * keySeconds (h));
                if (std::abs (now - headAt) > 0.4f) { for (float x : { headAt, now }) if (x >= 0) repaint ((int) x - 3, 20, 7, getHeight() - 110); headAt = now; }
            }
            void still (G& g)
            {
                const auto r = getLocalBounds().toFloat(); g.fillAll (col (T().bg));
                const bool day = &T() == &kLight;                       // a glass window in a turned metal frame
                g.setColour (juce::Colours::black.withAlpha (day ? 0.20f : 0.5f)); g.fillRoundedRectangle (r.translated (0, 2.0f), 17);
                g.setGradientFill (juce::ColourGradient (col (day ? 0xfffdf8u : 0x6a615cu), 0, 0, col (day ? 0xa89e8eu : 0x171413u), r.getWidth() * 0.12f, r.getBottom(), false)); g.fillRoundedRectangle (r, 16);
                g.setGradientFill (juce::ColourGradient (col (day ? 0x8d8273u : 0x0b0908u), 0, 0, col (day ? 0xfffaf0u : 0x5a524du), 0, r.getBottom(), false)); g.fillRoundedRectangle (r.reduced (4.0f), 12.5f);
                g.setGradientFill (juce::ColourGradient (col (T().inset).brighter (0.01f), 0, 0, col (T().inset).brighter (0.06f), 0, r.getBottom(), false)); g.fillRoundedRectangle (r.reduced (5.2f), 11.5f);
                { juce::Graphics::ScopedSaveState keep (g); juce::Path in; in.addRoundedRectangle (r.reduced (5.2f), 11.5f); g.reduceClipRegion (in);
                  for (int k = 0; k < 4; ++k) { g.setColour (juce::Colours::black.withAlpha (0.34f - 0.07f * (float) k)); g.drawRoundedRectangle (r.reduced (4.6f).translated (0, 0.8f + 1.3f * (float) k), 12, 2.0f); }
                  juce::Path glare; glare.startNewSubPath (r.getWidth() * 0.30f, 0); glare.lineTo (r.getWidth() * 0.50f, 0); glare.lineTo (r.getWidth() * 0.34f, r.getBottom()); glare.lineTo (r.getWidth() * 0.14f, r.getBottom()); glare.closeSubPath();
                  g.setColour (juce::Colours::white.withAlpha (0.018f)); g.fillPath (glare); }
                text (g, "Timing", R (15, 12, 120, 22), fell (19), kScreenInk);
                const int f = fps(); const Str where = f > 0 ? "hit: frame " + Str (juce::roundToInt (hit * (float) f)) + ", " + Str (hit, 2) + " s" : "hit: " + Str (hit, 2) + " s"; text (g, where, R (15, 61, 160, 18), mono (11.5f), kScreenInk);
                text (g, "Everything", R (15, 80, 150, 20), fell (16), kScreenInk); text (g, "with the low end under it", R (15, 99, 160, 14), plex (10.5f), kScreenMuted);
                const float yB = base();
                for (int i = 0; ; ++i) { const float u = step * (float) i, t = u / (float) (f > 0 ? f : 1); if (t > range * 1.0001f || i > 80) break; const float x = xOf (t); g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRect (R (x, 26, 1, yB - 26)); text (g, f > 0 ? Str (juce::roundToInt (u)) : Str (u, step < 0.1f ? 2 : step < 1 ? 2 : 0), R (x + 3, 22, 40, 13), mono (9.5f), kScreenMuted.withAlpha (0.8f)); }
                if (! peak.empty() && clip != nullptr)
                {
                    float top = 1.0e-4f; for (float v : peak) top = juce::jmax (top, v); const float mid = waveMid(), amp = 29 + extra * 0.12f;
                    auto at = [] (const std::vector<float>& v, float a, float b) { float m = 0; for (int k = juce::jmax (0, (int) (a * 1000)), z = juce::jmin ((int) v.size(), (int) (b * 1000) + 1); k < z; ++k) m = juce::jmax (m, v[(size_t) k]); return m; };
                    for (float x = x0; x < x1; x += 4) { const float a = tOf (x), b = tOf (x + 4), p = std::sqrt (at (peak, a, b) / top), q = std::sqrt (at (low, a, b) / top); if (p <= 0.004f) continue; g.setColour (kScreenInk.withAlpha (0.18f)); g.fillRect (R (x, mid - amp * p, 2, 2 * amp * p)); if (q > 0.01f) { g.setColour (kScreenInk.withAlpha (0.36f)); g.fillRect (R (x, mid - amp * q * 0.8f, 2, 2 * amp * q * 0.8f)); } }
                }
                else text (g, h.p.shop().all.working ? "Listening to the whole sound..." : "", R (x0, waveMid() - 10, x1 - x0, 20), plex (11), kScreenMuted, Just::centred);
                // the layers, the chosen one on top
                std::vector<int> order; for (int l = 0; l < kLayers; ++l) if (l != h.layer && span[(size_t) l].on) order.push_back (l); if (span[(size_t) h.layer].on) order.push_back (h.layer);
                auto get = [&h = h] (int c) { return h.get (c); }; int bar = 0;
                for (int l = 0; l < kLayers; ++l)
                {
                    const auto& s = span[(size_t) l]; if (! s.on) continue; const bool sounds = marks::heard (get, l) && ! s.silent; const float y = yB + 5 + 2.8f * (float) bar++;
                    g.setColour (l == h.layer ? slotCol (l, sounds ? 0.9f : 0.3f) : kScreenInk.withAlpha (sounds ? 0.22f : 0.09f)); g.fillRoundedRectangle (R (xOf (s.start), y, juce::jmax (4.0f, xOf (s.end) - xOf (s.start)), 1.9f), 1);
                }
                for (int l : order)
                {
                    const auto& s = span[(size_t) l]; const bool sel = l == h.layer, sounds = marks::heard (get, l) && ! s.silent; if (s.silent || s.y.empty()) continue; const float a = xOf (s.start), b = xOf (s.end), tallest = levelTall (l);
                    juce::Path p; p.startNewSubPath (a, yB); for (int i = 0; i < (int) s.y.size(); ++i) p.lineTo (a + (b - a) * (float) (i + 1) / (float) s.y.size(), yB - tallest * std::pow (s.y[(size_t) i], 0.55f)); p.lineTo (b, yB); p.closeSubPath();
                    if (sel) { g.setGradientFill (juce::ColourGradient (slotCol (l, sounds ? 0.50f : 0.08f), 0, yB - tallest, slotCol (l, sounds ? 0.06f : 0.02f), 0, yB, false)); g.fillPath (p); }
                    g.setColour (sel ? slotCol (l, sounds ? 0.95f : 0.35f) : kScreenInk.withAlpha (sounds ? 0.30f : 0.12f)); g.strokePath (p, juce::PathStrokeType (sel ? 2.0f : 1.0f));
                }
                std::vector<R> tags;
                for (int l = 0; l < kLayers; ++l)
                {
                    const auto& s = span[(size_t) l]; if (! s.on || s.silent || s.y.empty()) continue; const Str n = Str (l + 1) + " " + engineWord (h, l); const auto f2 = fell (13.5f); const float w = wide (n, f2) + 10;
                    size_t top = 0; for (size_t i = 1; i < s.y.size(); ++i) if (s.y[i] > s.y[top] + 1.0e-4f) top = i; const float px = xOf (s.start) + (xOf (s.end) - xOf (s.start)) * (float) top / (float) s.y.size(), py = yB - levelTall (l) * std::pow (s.y[top], 0.55f);
                    R q (juce::jlimit (x0, x1 - w, px + 6), juce::jlimit (38.0f, yB - 20, py - 17), w, 16);
                    for (int go = 0; go < 14; ++go) { bool hitTag = false; for (const auto& o : tags) if (o.intersects (q)) { q.setY (o.getBottom() + 1); hitTag = true; } if (! hitTag) break; } tags.push_back (q);
                    g.setColour (col (0x0c0908, 0.82f)); g.fillRoundedRectangle (q, 5); text (g, n, q, f2, l == h.layer ? slotCol (l) : kScreenMuted, Just::centred);
                }
                // silent layers: they start after the key is let go
                for (int l = 0; l < kLayers; ++l) if (span[(size_t) l].on && span[(size_t) l].silent) { const float x = juce::jlimit (x0, x1 - 140, xOf (span[(size_t) l].start)); text (g, Str (l + 1) + " starts after the end", R (x + 4, yB - 16, 140, 13), plex (10), l == h.layer ? slotCol (l, 0.8f) : kScreenMuted); }
                // flags
                const float fx[4] = { x0, swing >= 0 ? xOf (swing) : -1, xOf (hit), xOf (settle) }; const char* const fn[4] = { "START", "SWING", "HIT", "SETTLE" };
                const auto at = flags();
                for (int i = 0; i < 4; ++i)
                {
                    if (fx[i] < 0) continue; const R q = at[(size_t) i]; if (i == 2) { g.setColour (kScreenInk.withAlpha (0.6f)); g.fillRect (R (fx[i] - 0.7f, 18, 1.8f, yB + 26 - 18)); }
                    g.setColour (i == 2 ? kScreenInk : col (0xc9b891)); g.fillRoundedRectangle (q, 2.5f); text (g, fn[i], q.reduced (4, 0).translated (0, 0.3f), mono (9), col (0x1d1714));
                }
            }
            // START, SWING, HIT, SETTLE: the hit's flag stands on its line, the others give way to it and to each other
            std::array<R, 4> flags() const
            {
                std::array<R, 4> q; const auto box = [] (float x) { return R (x, 6, 42, 12); };
                q[2] = box (juce::jlimit (x0 - 18, x1 - 42, xOf (hit) - 18));
                q[0] = box (juce::jmin (x0, q[2].getX() - 45));
                q[1] = swing >= 0 ? box (juce::jlimit (q[0].getRight() + 3, juce::jmax (q[0].getRight() + 3, q[2].getX() - 45), xOf (swing))) : R();
                q[3] = box (juce::jlimit (q[2].getRight() + 3, x1 - 42, xOf (settle)));
                return q;
            }
            void paint (G& g) override
            {
                const float z = juce::jlimit (1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
                if (ground.isNull() || ground.getWidth() != juce::roundToInt ((float) getWidth() * z) || textHook != nullptr) { ground = juce::Image (juce::Image::RGB, juce::roundToInt ((float) getWidth() * z), juce::roundToInt ((float) getHeight() * z), false); G q (ground); q.addTransform (juce::AffineTransform::scale (z)); still (q); }
                g.drawImageTransformed (ground, juce::AffineTransform::scale (1 / z));
                if (headAt >= 0) { g.setColour (kScreenInk.withAlpha (0.85f)); g.fillRect (R (headAt - 0.6f, 24, 1.4f, base() - 24)); }
                if (key_ && hasKeyboardFocus (false)) ring (g, getLocalBounds().toFloat(), 14);
            }
            bool key_ = false;

            // ---- the mouse
            int flagAt (P2 p) const
            {
                if (std::abs (p.x - xOf (hit)) < 4 && p.y < base()) return 2;      // the hit's line can be grabbed anywhere
                if (p.y > 22) return -1; const auto q = flags();
                if (q[2].expanded (5, 6).contains (p)) return 2; if (swing >= 0 && q[1].expanded (2, 6).contains (p)) return 1; if (q[3].expanded (2, 6).contains (p)) return 3; return -1;
            }
            int shapeAt (P2 p, bool& end) const
            {
                end = false; if (p.y < 26 || p.y > base() + 30 || p.x < x0 - 8) return -1;
                std::vector<int> order; if (span[(size_t) h.layer].on) order.push_back (h.layer); for (int l = kLayers; --l >= 0;) if (l != h.layer && span[(size_t) l].on) order.push_back (l);
                for (int l : order) { const auto& s = span[(size_t) l]; if (s.silent) continue; if (std::abs (p.x - xOf (s.end)) < 7 && p.y > base() - levelTall (l) - 6) { end = true; return l; } }
                int best = -1; float bestH = 1.0e9f;      // the lowest shape under the mouse: the small ones stay reachable inside the big ones
                for (int l : order) { const auto& s = span[(size_t) l]; if (p.x < xOf (s.start) - 3 || p.x > xOf (s.end)) continue; const float y = yAt (l, juce::jmax (p.x, xOf (s.start) + 1)); if (p.y >= y - 5 && base() - y < bestH) { bestH = base() - y; best = l; } }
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

        //====================================================================== the eight layers as tiles with their toys
        struct LayerTile : Ctl
        {
            LayerTile (Host& x, int layer) : Ctl (x), l (layer) { setOpaque (true); setWantsKeyboardFocus (true); setTitle ("Layer " + Str (layer + 1)); tip = "Click to choose this layer. Double-click to change its engine."; }
            int l; LiveToy toy; std::uint64_t seen = 0;
            R toyBox() const { return { 2, 3, 56, (float) getHeight() - 6 }; } R mBox() const { return { 105, (float) getHeight() - 24, 18, 18 }; } R sBox() const { return mBox().translated (21, 0); } R tieBox() const { return { 118, 22, 28, 16 }; }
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
                const auto r = getLocalBounds().toFloat(); const bool sel = h.layer == l, on = used (h, l); g.fillAll (col (T().inset).brighter (0.055f));
                const R face_ = r.reduced (1.5f).withTrimmedBottom (2.5f);      // a raised block: its shadow below, its lit upper edge
                g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (face_.translated (0, 3.0f), 10);
                g.setGradientFill (juce::ColourGradient (col (sel ? 0x4c433fu : 0x3a3431u), 0, face_.getY(), col (sel ? 0x2b2523u : 0x1f1b1au), 0, face_.getBottom(), false)); g.fillRoundedRectangle (face_, 10);
                g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.22f), 0, face_.getY(), juce::Colours::white.withAlpha (0.0f), 0, face_.getCentreY(), false)); g.drawRoundedRectangle (face_.reduced (1.2f), 9, 1.2f);
                g.setColour (sel ? slotCol (l) : juce::Colours::white.withAlpha (0.10f)); g.drawRoundedRectangle (face_, 10, sel ? 1.8f : 1.0f);
                toy.draw (g, toyBox());
                const float x = 62, W = r.getWidth() - x - 3; const Str n = Str (l + 1) + " " + engineWord (h, l); text (g, n, R (x, 5, W, 18), named (n, W, 14.5f), on ? kScreenInk : kScreenMuted);
                if (on)
                {
                    int from; const int t = tieInto (from);
                    text (g, roleOf (h, l), R (x, 23, t >= 0 ? 54.0f : W, 13), plex (10.5f), kScreenMuted); text (g, Str (juce::roundToInt (h.get (layerP (l, lLevel)))) + " dB", R (x, 41, 42, 15), mono (10.5f), kScreenInk);
                    for (int i = 0; i < 2; ++i) { const R q = i == 0 ? mBox() : sBox(); const bool o = h.on (layerP (l, i == 0 ? lMute : lSolo)); const Col c = i == 0 ? col (0xf0e9df) : col (kDark.solo); g.setColour (col (0x45403d)); g.fillRoundedRectangle (q, kBtn); if (o) { g.setColour (c.withAlpha (0.30f)); g.fillRoundedRectangle (q, kBtn); chosen (g, q, c); } text (g, i == 0 ? "M" : "S", q, plex (10.5f, 2), kScreenInk, Just::centred); }
                    if (t >= 0) { const R q = tieBox(); g.setColour (slotCol (from, 0.28f)); g.fillRoundedRectangle (q, 8); tieIcon (g, h.st().tie[(size_t) t].kind, R (q.getX() + 4, q.getY() + 3, 10, 10), kScreenInk); text (g, Str (from + 1), R (q.getX() + 15, q.getY(), 11, q.getHeight()), mono (10.5f), kScreenInk, Just::centred); }
                }
                else text (g, "+ engine", R (x, 28, W, 15), plex (11), kScreenMuted);
                ring (g, r, 10);
            }
            void mouseUp (const juce::MouseEvent& e) override
            {
                if (e.mods.isPopupMenu() || ! getLocalBounds().contains (e.getPosition())) return; const auto p = e.position;
                if (used (h, l) && (mBox().expanded (1.5f).contains (p) || sBox().expanded (1.5f).contains (p))) { const int c = layerP (l, mBox().expanded (1.5f).contains (p) ? lMute : lSolo); h.change (c, h.on (c) ? 0.0f : 1.0f); h.remake(); return; }
                int from; if (const int t = tieInto (from); t >= 0 && tieBox().contains (p)) { h.look (l, t); h.goTo (1); return; }
                h.look (l, h.tie); if (! used (h, l)) openEnginePicker (h, *this, l);
            }
            void mouseDoubleClick (const juce::MouseEvent& e) override { if (e.x < 60) openEnginePicker (h, *this, l); }
            bool keyPressed (const juce::KeyPress& k) override { if (! k.isKeyCode (juce::KeyPress::returnKey)) return false; h.look (l, h.tie); return true; }
        };

        //====================================================================== dials and sliders
        struct Dial : ValueCtl      // a soft knob with its number in it; its word under it
        {
            using ValueCtl::ValueCtl; float rad = 21, numSize = 11.5f, nameSize = 13, lift = 0; bool named_ = true; std::function<Str (float)> num;
            P2 mid() const { return { (float) getWidth() * 0.5f, rad + 9 + lift }; }
            R valueArea() const override { return R (juce::jmax (40.0f, 2 * rad - 6), 17).withCentre (mid()); }
            bool clickTypes() const override { return false; }
            void paint (G& g) override
            {
                const P2 m = mid(); const bool ok = alive(), busy = ok && (dragging || h.touched == c); const float al = ok ? 1.0f : dimmed(), n = norm(), q = rad + 3;
                g.setOpacity (1); ringDial (g, m, rad, n, twoSided() ? zero() : 0.0f, colour, ok, hot, dragging, true, h.rowsOf (c) == 0);
                int at = 0; for (int i = 0; i < kRows && at < 2; ++i) if (const auto& r = h.st().row[(size_t) i]; r.used() && r.dest == c && r.on)
                {
                    const float a = h.get (pRows + i) * 0.01f, lo_ = juce::jlimit (0.0f, 1.0f, r.both ? n - std::abs (a) : juce::jmin (n, n + a)), hi_ = juce::jlimit (0.0f, 1.0f, r.both ? n + std::abs (a) : juce::jmax (n, n + a)); juce::Path p; const float d = q + 4.0f + 2.8f * (float) at++; p.addCentredArc (m.x, m.y, d, d, 0, -2.3562f + 4.7124f * lo_, -2.3562f + 4.7124f * hi_, true); g.setColour (srcCol (r.source)); g.strokePath (p, juce::PathStrokeType (1.7f));
                }
                if (key && hasKeyboardFocus (false)) { g.setColour (col (T().value)); g.drawEllipse (R (2 * q + 9, 2 * q + 9).withCentre (m), 1.2f); }
                if (h.learnt (c) == -1) { g.setColour (col (T().solo)); g.drawEllipse (R (2 * q + 12, 2 * q + 12).withCentre (m), 1.6f); }
                if (box == nullptr && (! resting (num ? num (h.get (c)) : shown()) || hot || busy)) { const float room = 2 * rad - 13; float px = numSize; const Str s = num ? num (h.get (c)) : shown(); Str v = s; while (px > 9 && wide (v, mono (px)) > room) px -= 0.25f; if (wide (v, mono (px)) > room) { float unused; v = fitValue (s, room, unused); } text (g, v, R (2 * rad, 20).withCentre (m), mono (px), col (busy ? T().accentText : T().text, al), Just::centred); }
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
            R toyBox() const { return { 2, ((float) getHeight() - 26) * 0.5f, 26, 26 }; }
            Str words() const
            {
                if (! h.on (fxOn (f))) return "off";
                auto v = [this] (int d) { return h.get (fxP (f, d)); };
                switch (f) { case xDrive: return "+" + Str (juce::roundToInt (v (0))) + " dB"; case xChorus: return Str (juce::roundToInt (v (0))) + " voices"; case xTransient: return (v (0) >= 0 ? "+" : "") + Str (juce::roundToInt (v (0))) + " attack"; case xEq: return "8 bands"; case xComp: return Str (v (1), 1) + " : 1"; case xReverb: return "Mix " + Str (juce::roundToInt (v (kFxDials[xReverb] - 1))) + " %"; default: return "Mix " + Str (juce::roundToInt (v (kFxDials[f] - 1))) + " %"; }
            }
            void flip() { h.change (fxOn (f), h.on (fxOn (f)) ? 0.0f : 1.0f); h.remake(); repaint(); }
            void open() { h.focusFx = f; h.status = Str (kEffect[f]) + " is open below."; h.remake(); repaint(); }
            void tick() override { const bool moved = toy.updateFx (h, f, 52, 52); const Str n = words() + (h.st().fxBypass ? "-" : "") + (h.focusFx == f ? "*" : ""); if (n != was) { was = n; repaint(); } else if (moved) repaint (toyBox().toNearestInt()); }
            void paint (G& g) override
            {
                const auto r = getLocalBounds().toFloat(); const bool on = h.on (fxOn (f)), live = on && ! h.st().fxBypass; const R b = r.reduced (1, 0.5f); if (live) flatOn (g, b, tinted (kFxTint[f]), hot); else flatKey (g, b, hot); if (key) ring (g, r, kBtn);
                g.setColour (col (T().inset, live ? 1.0f : 0.45f)); g.fillRoundedRectangle (toyBox(), 6); g.setOpacity (live ? 1.0f : 0.4f); toy.draw (g, toyBox()); g.setOpacity (1);
                if (live) chosen (g, b, tinted (kFxTint[f]));      // the line again, over the toy's foot
                text (g, kEffect[f], R (32, 4, r.getWidth() - 40, 13), plex (11.5f, 2), col (T().text, on ? 1.0f : 0.75f)); if (on || hot) text (g, words(), R (32, 18, r.getWidth() - 35, 11), plex (10), col (T().muted));
                if (h.focusFx == f) { g.setColour (col (T().accent)); g.drawRoundedRectangle (b.reduced (0.5f), kBtn, 1.6f); }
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
        void openComposer (Host& h)
        {
            sheet (h, R (200, 150, 640, 92), { { "Compose", col (T().accent) } }, [] (Panel& p, int)
            {
                Host& H = p.h; sheetHead (p, "Compose", "A new event sound from what it does, what it is made of and how big it is.");
                auto pick = [&p, &H] (float x, float w, juce::StringArray items, int CabalProcessor::* which) { p.menu (R (x, 52, w, 21), std::move (items), [&H, which] { return H.p.*which; }, [&H, which] (int v) { H.p.*which = v; }); };
                pick (12, 150, list (compose::kAction), &CabalProcessor::composeAction); pick (170, 130, list (compose::kMaterial), &CabalProcessor::composeMaterial); pick (308, 120, list (compose::kSize), &CabalProcessor::composeSize);
                auto make = [&H] (bool again) { if (again) H.p.composeSeed = (std::uint32_t) (juce::Random::getSystemRandom().nextInt (899999) + 100000); if (! H.p.applyComposed()) return; for (int l = 0; l < kLayers; ++l) if (used (H, l)) { H.look (l, 0); break; } H.status = H.p.presetName (H.p.getPresetIndex()) + " is composed."; H.audition(); H.remake(); };
                auto& a = p.button (R (440, 50, 90, 26), "Compose", [make] { make (false); }); a.primary = true; p.button (R (538, 50, 90, 26), "Again", [make] { make (true); }).tip = "Another one of the same kind.";
            }, 0);
        }

        //====================================================================== the page
        struct Main : Page
        {
            Screen* screen = nullptr; std::array<LayerTile*, kLayers> tile {}; std::vector<std::unique_ptr<Ctl>> dyn, focus; std::vector<std::unique_ptr<Ctl>>* into = &dyn; int builtH = 0, shownLayer = -1, shownEngine = -1, shownFx = -1, shownWay = -1;
            int way() const { return (h.on (layerS (h.layer, sToF1)) ? 1 : 0) + (h.on (layerS (h.layer, sToF2)) ? 2 : 0) + 4 * (h.p.desk.toy != 0 ? 1 : 0); }      // focus: the panel in the middle, built anew by itself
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
                const float e = extra(); const R card[] = { { 13, 390, 150, 278 }, { 170, 390, 150, 278 }, { 327, 390, 470, 278 }, { 804, 390, 266, 278 }, { 1077, 390, 190, 278 }, { 13, 672, 1254, 35 }, { 13, 709, 833, 90 }, { 855, 709, 412, 90 } };
                for (auto q : card) { q = q.translated (0, e); if (! g.clipRegionIntersects (q.expanded (6).toNearestInt())) continue; face (g, q, Face::plate, 14, col (T().panel), {}, 1); face (g, q, Face::plate, 14, col (T().panel)); }
                const Col ink = col (T().text), muted = col (T().muted);
                text (g, "Epic", R (13, 519 + e, 150, 28), fell (23), ink, Just::centred); text (g, "Bass", R (170, 519 + e, 150, 28), fell (23), ink, Just::centred);
                const int l = h.layer, f = h.focusFx; g.setColour (f >= 0 ? tinted (kFxTint[f]) : slotPage (l)); g.fillEllipse (R (8, 8).withCentre ({ 341, 408 + e }));
                if (f >= 0) text (g, kEffect[f], R (350, 398 + e, 180, 21), fell (18), ink);
                else { const Str t = used (h, l) ? Str (l + 1) + " " + engineWord (h, l) + ", " + (roleOf (h, l) == "hit" ? Str ("the hit") : roleOf (h, l)) : Str (l + 1) + " Empty"; text (g, t, R (350, 398 + e, 248, 21), named (t, 248, 18), ink); }
                text (g, "Effects", R (816, 397 + e, 100, 22), fell (17), ink); text (g, "Macros", R (1089, 397 + e, 120, 22), fell (17), ink);
                text (g, "Takes", R (23, 713 + e, 56, 22), fell (19), ink); text (g, Str (juce::jmin (8, juce::jmax (1, h.p.shop().setCount > 0 ? h.p.shop().setCount : 8))) + " performances of the whole event", R (78, 716 + e, 180, 18), plex (10.5f), muted);
                text (g, "How far", R (260, 715 + e, 44, 18), plex (11.5f), col (T().text2)); text (g, Str (juce::roundToInt (h.st().vary.reach)) + " %", R (408, 715 + e, 40, 18), mono (11), ink); text (g, "Keep", R (450, 715 + e, 30, 18), plex (11.5f), muted);
                text (g, "Deliver", R (865, 713 + e, 76, 22), fell (19), ink);
                if (f < 0 && ! used (h, l)) text (g, "Nothing in this layer yet.", R (327, 500 + e, 470, 20), plex (12), muted, Just::centred);
            }
            // a row of up to eight dials under the toy, each with what moves it
            void knob (int i, int n, int c, const Str& name, Col colour, const DialInfo* di = nullptr)
            {
                const float e = extra(), cx = 562.0f - 28.5f * (float) (n - 1) + 57.0f * (float) i;
                auto& d = put<Dial> (R (cx - 28, 574 + e, 56, 78), c, name, colour, di); d.rad = 21; d.nameSize = 12.5f; d.setTitle (name);
                if (c >= pFx && c < pSendA) { d.tip = name + "."; }
                put<ModChip> (R (cx - 27, 652 + e, 54, 13), c);
            }
            void effectPanel (int f)
            {
                Host* H = &h; const float e = extra(); const Col own = tinted (kFxTint[f]);
                toggle (R (540, 398 + e, 52, 21), "On", [H, f] { H->change (fxOn (f), H->on (fxOn (f)) ? 0.0f : 1.0f); H->remake(); }, [H, f] { return H->on (fxOn (f)); }, "This effect in or out of the chain.");
                put<ModulePill> (R (609, 397 + e, 180, 22), -1, f);
                auto& toy = put<BigToy> (R (335, 424 + e, 454, 148), 0, f); toy.corner = true;
                const R at (341, 430 + e, 136, 21);
                auto choose = [this, H, f, at] (juce::StringArray items, const Str& tip) { auto& m = put<Menu> (at, std::move (items), [H, f] { return H->geti (fxS (f, vA)); }, [H, f] (int v) { H->change (fxS (f, vA), (float) v); H->audition(); }); m.ctl = fxS (f, vA); m.tip = tip; };
                auto press = [this, H, f, at] (const char* name) { toggle (at.withWidth (76), name, [H, f] { H->change (fxS (f, vA), H->on (fxS (f, vA)) ? 0.0f : 1.0f); }, [H, f] { return H->on (fxS (f, vA)); }, {}); };
                switch (f)
                {
                    case xDrive: choose ({ "Tape", "Tube", "Transformer", "Soft clip", "Hard clip", "Diode", "Fold", "Rectify", "Fuzz", "Crush" }, "Which kind of drive."); break;
                    case xChorus: choose ({ "Ensemble", "Flanger", "Comb" }, "Which kind."); break;
                    case xTransient: choose ({ "Full range", "Lows", "Mids", "Highs" }, "Which part it shapes."); break;
                    case xDelay: choose ({ "Clean", "Tape", "Dark", "Crushed" }, "How the echoes sound."); break;
                    case xReverb: choose ({ "Hall", "Room", "Plate", "Cave", "Spring" }, "The room."); break;
                    case xComp: { juce::StringArray ks { "Key: itself" }; for (int i = 0; i < kLayers; ++i) ks.add ("Key: " + Str (i + 1) + " " + h.layerName (i)); choose (std::move (ks), "What the compressor listens to."); break; }
                    case xTape: press ("Stop now"); break;
                    case xGrain: press ("Freeze"); break;
                    case xAfter: press ("Hold"); break;
                    default: break;
                }
                button (R (683, 430 + e, 100, 21), "All of it: Crypt >", [H, f]
                {
                    H->goTo (2); juce::Component::SafePointer<juce::Component> root (H->root);
                    juce::MessageManager::callAsync ([root, f] { if (auto* w = dynamic_cast<Window*> (root.getComponent())) { int k = 0; for (auto& c : w->page[2]->parts) if (auto* q = dynamic_cast<Panel*> (c.get())) { if (k == (f < 6 ? 1 : 2)) q->open (f < 6 ? f : f - 6); ++k; } } });
                }, "Every control of this effect, and its graphs.");
                struct Six { int n; int d[8]; const char* name[8]; };
                static const Six six[kFx] = {
                    { 6, { 0, 1, 2, 3, 4, 5 }, { "Drive", "Bias", "Low keep", "Tone", "Output", "Mix" } }, { 6, { 0, 1, 2, 3, 4, 7 }, { "Voices", "Rate", "Depth", "Delay", "Feedback", "Mix" } },
                    { 6, { 0, 1, 2, 3, 4, 5 }, { "Attack", "Sustain", "Speed", "Length", "Output", "Mix" } }, { 8, {}, { "Band 1", "Band 2", "Band 3", "Band 4", "Band 5", "Band 6", "Band 7", "Band 8" } },
                    { 6, { 0, 1, 3, 4, 6, 7 }, { "Threshold", "Ratio", "Attack", "Release", "Makeup", "Mix" } }, { 5, { 0, 1, 2, 3, 5 }, { "Stop", "Hold", "Start", "Curve", "Mix" } },
                    { 7, { 12, 13, 14, 15, 16, 17, 18 }, { "Feedback", "Low cut", "High cut", "Ducking", "Waver", "Width", "Mix" } }, { 6, { 0, 1, 2, 3, 4, 5 }, { "Size", "Density", "Scatter", "Octaves", "Reverse", "Mix" } },
                    { 6, { 0, 1, 2, 3, 4, 5 }, { "Fade", "Smear", "Focus", "Bend", "Tilt", "Mix" } }, { 6, { 0, 1, 2, 5, 6, 7 }, { "Size", "Decay", "Pre-delay", "Early", "Motion", "Mix" } } };
                const auto& k = six[f]; for (int i = 0; i < k.n; ++i) knob (i, k.n, f == xEq ? eqBand (i, 1) : fxP (f, k.d[i]), k.name[i], own);
            }
            void layerPanel (int l)
            {
                Host* H = &h; const float e = extra(); const int en = h.engineOf (l);
                auto& title = button (R (348, 398 + e, 250, 21), "", [this, H] { openEnginePicker (*H, *this, H->layer); }, "Click to change this layer's engine."); title.flat = true;
                if (en >= kEngines) { button (R (462, 532 + e, 200, 34), "+ Choose an engine", [this, H] { openEnginePicker (*H, *this, H->layer); }); return; }
                put<ModulePill> (R (609, 397 + e, 180, 22), l, -1);
                // on the left the toy, or what happens inside the engine
                const R left (335, 424 + e, 224, 148);
                if (h.p.desk.toy != 0) { auto& toy = put<BigToy> (left, l); toy.corner = true; }
                else picture (left.withTrimmedTop (21), [l] (Panel& p) { mainInsideView (p, p.getLocalBounds().toFloat(), l); });
                auto& in = toggle (R (505, 424 + e, 54, 19), "Inside", [H] { H->p.desk.toy ^= 1; H->remake(); }, [H] { return H->p.desk.toy == 0; }, "What happens inside the engine, in place of the toy."); in.px = 11;
                // on the right the model, the filter and the envelope with their numbers
                juce::StringArray items; int c = 0; bool redial = false;
                if (model (l, items, c, redial)) { auto& m = put<Menu> (R (565, 424 + e, 120, 21), items, [H, c] { return H->geti (c); }, [H, c, l, redial] (int v) { H->change (c, (float) v); if (redial) { const int en2 = H->engineOf (l); for (int d = 0; d < kDials; ++d) { const auto& i = dialInfo (en2, d, v); H->change (layerP (l, d), unwarp (i.def, i.lo, i.hi, i.centre)); } } H->audition(); H->remake(); }); m.colour = col (T().text); }
                button (R (689, 424 + e, 40, 21), "Roll", [this] { roll(); }, "New values for this layer's six source dials.");
                button (R (732, 424 + e, 57, 21), "Spirits >", [H] { H->goTo (0); }, "All of this layer's settings.");
                const int f = h.on (layerS (l, sToF1)) ? 0 : h.on (layerS (l, sToF2)) ? 1 : -1; const float w = 112;
                auto num = [this, e] (float x, float y, int c2, const char* name) { auto& n = put<Num> (R (x, y + e, 110, 15), c2, name, col (T().value)); n.tip = Str (name) + " of this layer."; return &n; };
                if (f >= 0) { picture (R (565, 448 + e, 224, 34), [f] (Panel& p) { mainFilterView (p, p.getLocalBounds().toFloat(), f); }); num (565, 483, filterP (f, fCutoff), "Cutoff")->tip = "Filter " + Str (f + 1) + ", for every layer on it."; num (565 + w + 2, 483, filterP (f, fReso), "Reso")->tip = "Filter " + Str (f + 1) + ", for every layer on it."; }
                else button (R (565, 456 + e, 224, 24), "Past the filters. Send it to Filter 1", [H, l] { H->change (layerS (l, sToF1), 1); H->remake(); }, "This layer does not pass a filter now.");
                picture (R (565, 501 + e, 224, 34), [l] (Panel& p) { mainEnvView (p, p.getLocalBounds().toFloat(), l); });
                num (565, 536, layerP (l, lA), "Attack"); num (565 + w + 2, 536, layerP (l, lD), "Decay"); num (565, 555, layerP (l, lOct), "Octave"); num (565 + w + 2, 555, layerP (l, lSemi), "Semitone");
                const Col own = tinted (kEngineTint[en]);
                for (int i = 0; i < 6; ++i) { const DialInfo* di = &dialInfo (en, i, h.mode (l)); knob (i, 8, layerP (l, i), di->name, own, di); }
                knob (6, 8, layerP (l, lLevel), "Level", col (T().value));
                const bool sync = h.on (layerS (l, sAmpSync)); knob (7, 8, layerS (l, sDelay), "Delay", col (T().value));
                for (auto it = focus.rbegin(); it != focus.rend(); ++it) if (auto* d = dynamic_cast<Dial*> (it->get())) { d->num = [sync] (float v) { return sync ? Str (v, 2) + " b" : v < 1 ? Str (juce::roundToInt (v * 1000)) + " ms" : Str (v, 2) + " s"; }; break; }
            }
            // a bare panel to stand one of SPIRITS' pictures in
            void picture (R r, std::function<void (Panel&)> make_) { auto& p = put<Panel> (r, std::vector<Panel::Tab> { { "", col (T().value) } }, std::function<void (Panel&, int)> ([make_] (Panel& q, int) { make_ (q); })); p.bare = true; p.make(); }
            void buildFocus()
            {
                focus.clear(); shownLayer = h.layer; shownEngine = h.engineOf (h.layer); shownFx = h.focusFx; shownWay = way(); into = &focus;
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
                const int l = h.layer; if (! used (h, l)) return; auto& r = juce::Random::getSystemRandom();
                for (int d = 0; d < 6; ++d) { const int c = layerP (l, d); if (h.st().locked (c)) continue; h.change (c, valueOf (control (c), 0.12f + 0.76f * r.nextFloat())); }
                h.audition(); h.status = "New dials for " + h.nodeName (l) + ". Undo brings the old ones back.";
            }
            void build()
            {
                if (getHeight() < 100) return; builtH = getHeight(); const float e = extra(); focus.clear(); dyn.clear(); into = &dyn;
                Host* H = &h;
                screen = &put<Screen> (R (13, 95, 1253, 290 + e)); screen->extra = e;
                auto& fps = put<Menu> (R (28, 131 + 0, 76, 20), juce::StringArray { "seconds", "30 fps", "60 fps" }, [H] { return H->p.desk.unit; }, [H] (int v) { H->p.desk.unit = v; }); fps.arrows = false; fps.colour = col (T().text);
                auto& dw = put<DragButton> (R (28, 214, 74, 23), "Drag WAV", [H]
                {
                    auto& w = H->p.shop(); if (w.all.files.empty() || ! w.allIsNew()) { H->status = "Still listening to the sound: try again in a moment."; if (! w.all.working) w.renderAll(); return juce::StringArray(); }
                    const auto f = w.format; std::vector<FileItem> one { { Shop::eventName (w.name()), w.all.files[0].clip } }; Str why; const auto got = writeFiles (one, f.place(), f, nullptr, why); if (got.isEmpty()) H->status = why; return got;
                }); dw.tip = "Drag the whole sound out as one file."; dw.px = 11.5f;
                button (R (28, 244, 74, 23), "Compose...", [H] { openComposer (*H); }, "Compose a new event sound: what it does, what it is made of, how big.");
                button (R (28, 274, 74, 23), "Swell...", [H] { openSwell (*H); }, "A swell made from this sound's own hit, rising into it.");
                for (int l = 0; l < kLayers; ++l) { tile[(size_t) l] = &put<LayerTile> (R (21.5f + 154.7f * (float) l, 316 + e, 150, 62), l); }

                // ---- Epic and Bass
                auto big = [this, e] (float cx, int c, const Str& n) { auto& d = put<Dial> (R (cx - 56, 413 + e, 112, 116), c, n, col (T().value)); d.lift = 8; d.rad = 40; d.numSize = 21; d.named_ = false; d.dragPx = 250; d.num = [] (float v) { return Str (juce::roundToInt (v)); }; d.setTitle (n); d.tip = n + ".";  };
                big (88, glob (uEpic), "Epic"); big (245, glob (uBass), "Bass");
                const struct { int c; const char* n; } ep[3] = { { uTailTime, "Scale" }, { uTail, "Tail" }, { uWidth, "Width" } }, bs[3] = { { uSubDrop, "Drop" }, { uSubGrit, "Grit" }, { uSubDecay, "Length" } };
                for (int i = 0; i < 3; ++i) { slider (R (21, 556 + e + 28.0f * (float) i, 134, 19), glob (ep[i].c), ep[i].n, 40, T().value); slider (R (178, 556 + e + 28.0f * (float) i, 134, 19), glob (bs[i].c), bs[i].n, 40, T().value); }
                put<Num> (R (21, 642 + e, 134, 17), glob (uClip), "Clip", col (T().value)); put<Num> (R (178, 636 + e, 134, 16), glob (uPunch), "Punch", col (T().value)); put<Num> (R (178, 653 + e, 134, 15), glob (uSubTune), "Tune", col (T().value));

                // ---- effects
                toggle (R (916, 396 + e, 80, 21), "Bypass all", [H] { H->edit ([] (State& s) { s.fxBypass = ! s.fxBypass; }); H->remake(); }, [H] { return H->st().fxBypass; }, "The whole effect chain off and on.");
                button (R (1000, 396 + e, 62, 21), "Crypt >", [H] { H->goTo (2); }, "Every effect's controls.");
                for (int i = 0; i < 10; ++i) put<FxTile> (R (i < 5 ? 810.0f : 939.0f, 422.0f + e + 35.0f * (float) (i % 5), 127, 33), kEffectAt[i]);
                slider (R (810, 602 + e, 124, 17), pSendA, "Send A", 40, T().value); slider (R (810, 622 + e, 124, 17), pSendB, "Send B", 40, T().value); slider (R (810, 642 + e, 124, 17), pFxMix, "Mix", 40, T().value);
                slider (R (940, 602 + e, 124, 17), glob (uRoom), "Room", 38, T().value); slider (R (940, 622 + e, 124, 17), glob (uWidth), "Width", 38, T().value);

                // ---- macros
                for (int m = 0; m < 8; ++m) { const auto& nm = h.st().macroName[(size_t) m]; const Str n = nm[0] ? Str (nm.data()) : Str (control (pMacros + m).name).fromLastOccurrenceOf (" ", false, false); put<MacroSlider> (R (1085, 422.0f + e + 30.0f * (float) m, 174, 25), pMacros + m, n, col (T().value)); }

                // ---- the modulators, to drag onto any dial
                { const auto all = stripSources(); const float one = 1248.0f / (float) all.size(); for (size_t i = 0; i < all.size(); ++i) { auto u = sourceCell (h, all[i]); u->setBounds (R (16 + one * (float) i, 674 + e, one - 2, 31).toNearestInt()); addAndMakeVisible (*u); dyn.push_back (std::move (u)); } }

                // ---- takes
                auto reach = [H] (float n) { H->edit ([n] (State& s) { s.vary.reach = std::round (n * 100); }); H->p.shop().reach = n; };
                put<Bar> (R (304, 716 + e, 100, 16), "How far the takes go from the sound", [H] { return H->st().vary.reach * 0.01f; }, [this, reach] (float n) { reach (n); repaint (400, 700 + (int) extra(), 60, 40); });
                toggle (R (482, 713 + e, 70, 21), "Hit frame", [H] { H->edit ([] (State& s) { s.vary.hitFrame = ! s.vary.hitFrame; }); }, [H] { return H->st().vary.hitFrame; }, "Every take keeps each layer's start, so the hit lands on the same frame.");
                toggle (R (556, 713 + e, 64, 21), "Timing", [H] { H->edit ([] (State& s) { s.vary.time = ! s.vary.time; }); }, [H] { return ! H->st().vary.time; }, "On: the takes keep the envelopes' times.");
                toggle (R (624, 713 + e, 56, 21), "Pitch", [H] { H->edit ([] (State& s) { s.vary.pitch = ! s.vary.pitch; }); }, [H] { return ! H->st().vary.pitch; }, "On: the takes keep the pitch.");
                auto& lk = button (R (684, 713 + e, 72, 21), "Lock parts", [this, H]
                {
                    juce::PopupMenu m; m.addSectionHeader ("Takes and rolls leave these alone"); for (int g = 0; g < kLockGroups; ++g) m.addItem (vary::kGroupName[g], true, H->st().lockedGroup (g), [H, g] { H->edit ([g] (State& s) { s.lockGroups ^= 1u << g; }); });
                    m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (H->root).withTargetScreenArea (localAreaToGlobal (juce::Rectangle<int> (684, 734 + (int) extra(), 72, 2))));
                }); lk.on = [H] { return H->st().lockGroups != 0; };
                button (R (760, 713 + e, 46, 21), "New", [this, H]
                {
                    H->edit ([] (State& s) { s.vary.count = 8; s.vary.seed = (std::uint32_t) juce::Random::getSystemRandom().nextInt (999999) + 1; s.vary.turn = {}; }); H->p.shop().makeSet(); H->status = "Making eight takes."; repaint();
                }, "Eight new takes of this sound.");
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
                for (auto& c : dyn) c->tick(); buildFocus();
            }
            void tick() override
            {
                if (dyn.empty() || getHeight() != builtH) build(); if (h.layer != shownLayer || h.engineOf (h.layer) != shownEngine || h.focusFx != shownFx || way() != shownWay) { buildFocus(); repaint(); }
                for (auto& c : dyn) c->tick(); for (auto& c : focus) c->tick();
                const auto now = stir (stir (stir (0, h.st().vary.reach), (float) h.p.shop().setCount), (float) roleOf (h, h.layer).hashCode()); if (now != drawn) { drawn = now; repaint (320, 390 + (int) extra(), 480, 40); repaint (0, 705 + (int) extra(), 460, 34); }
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
