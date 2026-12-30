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
            explicit Screen (Host& x) : Ctl (x) { setTitle ("Timing"); setWantsKeyboardFocus (true); tip = "Drag a shape sideways to move its start, up and down for its level, its right end for its length. Drag HIT to move the hit and what follows."; }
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
            float levelTall (int l) const { return juce::jlimit (0.15f, 1.0f, 1 + (h.get (layerP (l, lLevel)) - 6) / 36.0f) * tall(); }
            // the grimoire's loss flash: what Room left loses, and what a layer dragged down loses, lights bone, cools to ember and goes
            bool roomKnown = false; float roomNow = 1;
            static float fading (double since) { return juce::jlimit (0.0f, 1.0f, 1.0f - (float) (Host::nowMs() - since) / 1000.0f); }
            Col flashCol (float f) const { return col (0xc23b2b).interpolatedWith (col (0xf6ecd0), juce::jmax (0.0f, f * 2 - 1)).withAlpha (juce::jmin (1.0f, f * 1.6f)); }
            void drawLoss (G& g)
            {
                const R bar (16, 205, 92, 7); if (roomKnown && h.loss.roomShown < 0) h.loss.roomShown = roomNow;
                if (roomKnown) { if (roomNow < h.loss.roomShown - 0.01f) { h.loss.lostTo = h.loss.roomShown; h.loss.roomAt = Host::nowMs(); } h.loss.roomShown = roomNow; }
                g.setColour (col (Scr().inset)); g.fillPath (cut (bar.expanded (1.5f), 4)); g.setColour (col (T().gold, 0.65f)); g.strokePath (cut (bar.expanded (1.5f), 4), juce::PathStrokeType (1));
                g.setColour (col (Scr().text)); g.fillRect (R (bar.getX(), bar.getY(), bar.getWidth() * roomNow, bar.getHeight()));
                if (const float f = fading (h.loss.roomAt); f > 0 && h.loss.lostTo > roomNow) { g.setColour (flashCol (f)); g.fillRect (R (bar.getX() + bar.getWidth() * roomNow, bar.getY(), bar.getWidth() * (h.loss.lostTo - roomNow), bar.getHeight())); }
                if (const float f = fading (h.loss.shapeAt); f > 0 && h.loss.shapeLost >= 0)
                {
                    const auto& q = span[(size_t) h.loss.shapeLost]; if (q.y.empty()) return; const float a = xOf (q.start), b = xOf (q.end), now_ = levelTall (h.loss.shapeLost); if (h.loss.shapeWas <= now_) return;
                    juce::Path p; const int n = (int) q.y.size(); auto y = [&] (int i, float tall_) { return base() - tall_ * std::pow (q.y[(size_t) i], 0.55f); }; auto x = [&] (int i) { return a + (b - a) * (float) (i + 1) / (float) n; };
                    p.startNewSubPath (a, base()); for (int i = 0; i < n; ++i) p.lineTo (x (i), y (i, h.loss.shapeWas)); for (int i = n; --i >= 0;) p.lineTo (x (i), y (i, now_)); p.closeSubPath(); g.setColour (flashCol (f).withMultipliedAlpha (0.6f)); g.fillPath (p);
                }
            }
            int axis = 0; float level0 = 0;      // a shape being dragged: 1 along the time, 2 up and down for its level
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
                if ((fading (h.loss.roomAt) > 0 || fading (h.loss.shapeAt) > 0 || (roomKnown && std::abs (roomNow - h.loss.roomShown) > 0.01f))) repaint();
                listen(); gather(); if (h.grain == nullptr) h.grain = std::make_shared<Grain>(); auto& gr = *h.grain;
                if (gr.mask != 0 && (gr.part() >= 1 || ! sparksOn())) gr.mask = 0;
                const auto k = stamp(); if (k != key) { key = k; ground = {}; for (int l = 0; l < kLayers; ++l) gr.to[(size_t) l] = lineOf (l); gr.last = gr.to; repaint(); }
                if (gr.mask != 0) repaint();
                if (igniting (h)) { repaint(); for (int l = 0; l < kLayers; ++l) if (const float u = lit (h, l, 0.05, 0.08, 0.65); u > 0 && u < 1 && ! gr.to[(size_t) l].empty()) embers.emit (gr.to[(size_t) l][(size_t) (u * (float) (Grain::N - 1))], slotCol (l), 6); }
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
                    const auto& p = h.grain->to[(size_t) l]; const float u = lit (h, l, 0.05, 0.08, 0.65); if (p.empty() || u <= 0) continue; const int n = (int) (u * (float) (p.size() - 1)); const Col k = slotCol (l);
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
                    for (int n = (int) (loud * (h.slow ? 1.2f : 2.6f) + embers.r.nextFloat()); --n >= 0;) embers.emit ({ xOf (t), base (l) - levelTall (l) * loud }, slotCol (l), 7);
                }
                if (const auto area = embers.step(); ! area.isEmpty()) repaint (area);
            }
            void still (G& g)
            {
                const auto r = getLocalBounds().toFloat(); face (g, r.reduced (0.5f), Face::plate, 12, col (T().panel));
                {      // the timeline is a slate screen of its own, a blot of ink behind the hit
                    const R in (x0 - 10, 18, r.getRight() - 7 - (x0 - 10), base() + 30 - 18); const auto well = cut (in, 8); g.setColour (col (Scr().inset)); g.fillPath (well);
                    { juce::Graphics::ScopedSaveState keep (g); g.reduceClipRegion (well); inkBlot (g, { juce::jlimit (in.getX(), in.getRight(), xOf (hit)), in.getCentreY() }, in.getHeight() * 0.55f, col (0x000000, 0.16f), 7); }
                    g.setColour (col (T().gold, 0.55f)); g.strokePath (well, juce::PathStrokeType (1.0f));
                }
                gilt (g, r.reduced (0.5f).withTrimmedBottom (3.5f), 12, 5, 11, 0.9f);
                const int f = fps(); const Col muted = col (T().muted), ink = col (T().text); const float yB = base();
                text (g, "Timing", R (22, 7, 120, 22), fell (19), ink); diamondRule (g, 22, 114, 34, 0.9f);
                text (g, f > 0 ? "hit: frame " + Str (juce::roundToInt (hit * (float) f)) + ", " + Str (hit, 2) + " s" : "hit: " + Str (hit, 2) + " s", R (15, 60, 160, 18), mono (11), col (T().accentText));
                text (g, "Everything", R (15, 80, 150, 20), fell (16), ink); text (g, "with the low end under it", R (15, 99, 160, 14), plex (10.5f), muted);
                for (int i = 0; ; ++i) { const float u = step * (float) i, t = u / (float) (f > 0 ? f : 1); if (t > range * 1.0001f || i > 80) break; const float x = xOf (t); g.setColour (col (Scr().line2, 0.45f)); g.fillRect (R (x, kTop, 1, yB - kTop)); text (g, f > 0 ? Str (juce::roundToInt (u)) : Str (u, step < 1 ? 2 : 0), R (x + 3, 22, 40, 13), mono (9.5f), col (Scr().muted)); }
                if (! peak.empty() && clip != nullptr)
                {
                    float top = 1.0e-4f; for (float v : peak) top = juce::jmax (top, v); const float mid = waveMid(), amp = 29 + extra * 0.12f;
                    auto most = [] (const std::vector<float>& v, float a, float b) { float m = 0; for (int k = juce::jmax (0, (int) (a * 1000)), z = juce::jmin ((int) v.size(), (int) (b * 1000) + 1); k < z; ++k) m = juce::jmax (m, v[(size_t) k]); return m; };
                    for (float x = x0; x < x1(); x += 4) { const float a = tOf (x), b = tOf (x + 4), pk = std::sqrt (most (peak, a, b) / top), q = std::sqrt (most (low, a, b) / top); if (pk <= 0.004f) continue; g.setColour (col (Scr().text, 0.16f)); g.fillRect (R (x, mid - amp * pk, 2, 2 * amp * pk)); if (q > 0.01f) { g.setColour (col (Scr().text, 0.30f)); g.fillRect (R (x, mid - amp * q * 0.8f, 2, 2 * amp * q * 0.8f)); } }
                }
                auto get = [&h = h] (int c) { return h.get (c); }; const bool quiet = (h.grain != nullptr && h.grain->mask != 0) || igniting (h);
                std::vector<int> order; for (int l = 0; l < kLayers; ++l) if (l != h.layer && span[(size_t) l].on) order.push_back (l); if (span[(size_t) h.layer].on) order.push_back (h.layer);      // the chosen one on top
                int bar = 0; std::vector<R> tags;
                for (int l = 0; l < kLayers; ++l) { const auto& q = span[(size_t) l]; if (! q.on) continue; g.setColour (slotCol (l, marks::heard (get, l) && ! q.silent ? (l == h.layer ? 1.0f : 0.6f) : 0.2f)); g.fillRoundedRectangle (R (xOf (q.start), yB + 4 + 2.8f * (float) bar++, juce::jmax (4.0f, xOf (q.end) - xOf (q.start)), 1.9f), 1); }
                for (int l : order)
                {
                    const auto& q = span[(size_t) l]; if (quiet || q.silent || q.y.empty()) continue; const bool sel = l == h.layer; const float a = xOf (q.start), b = xOf (q.end), top_ = levelTall (l); const Col k = slotCol (l, marks::heard (get, l) ? 1.0f : 0.35f);
                    juce::Path line; line.startNewSubPath (a, yB); for (int i = 0; i < (int) q.y.size(); ++i) line.lineTo (a + (b - a) * (float) (i + 1) / (float) q.y.size(), yB - top_ * std::pow (q.y[(size_t) i], 0.55f));
                    juce::Path fill = line; fill.lineTo (b, yB); fill.closeSubPath(); g.setGradientFill (juce::ColourGradient (k.withMultipliedAlpha (sel ? 0.55f : 0.22f), 0, yB - top_, k.withMultipliedAlpha (sel ? 0.12f : 0.03f), 0, yB, false)); g.fillPath (fill);
                    g.setColour (k.withMultipliedAlpha (sel ? 1.0f : 0.8f)); g.strokePath (line, juce::PathStrokeType (sel ? 2.2f : 1.3f, juce::PathStrokeType::curved));
                }
                for (int l = 0; l < kLayers; ++l)      // the dots come first in the list of what a name must keep clear of
                {
                    const auto& q = span[(size_t) l]; if (! q.on || q.silent || q.y.empty()) continue;
                    size_t top = 0; for (size_t i = 1; i < q.y.size(); ++i) if (q.y[i] > q.y[top] + 1.0e-4f) top = i;
                    tags.push_back (R (13, 13).withCentre ({ xOf (q.start) + (xOf (q.end) - xOf (q.start)) * (float) top / (float) q.y.size(), yB - levelTall (l) * std::pow (q.y[top], 0.55f) }));
                }
                for (int l = 0; l < kLayers; ++l)
                {
                    const auto& q = span[(size_t) l]; if (! q.on) continue;
                    if (q.silent || q.y.empty()) { if (q.silent) text (g, Str (l + 1) + " starts after the end", R (juce::jlimit (x0, x1() - 140, xOf (q.start)) + 4, yB - 16, 140, 13), plex (10), slotCol (l, 0.8f)); continue; }
                    const Str n = Str (l + 1) + " " + engineWord (h, l); const auto f2 = fell (13.5f); const float w = wide (n, f2) + 10;
                    size_t top = 0; for (size_t i = 1; i < q.y.size(); ++i) if (q.y[i] > q.y[top] + 1.0e-4f) top = i; const float px = xOf (q.start) + (xOf (q.end) - xOf (q.start)) * (float) top / (float) q.y.size(), py = yB - levelTall (l) * std::pow (q.y[top], 0.55f);
                    const float rd = l == h.layer ? 5.0f : 3.8f; g.setColour (inkEdge()); g.fillEllipse (R (2 * rd + 2.6f, 2 * rd + 2.6f).withCentre ({ px, py })); g.setColour (juce::Colours::white); g.fillEllipse (R (2 * rd, 2 * rd).withCentre ({ px, py }));
                    R box (juce::jlimit (x0, x1() - w, px + 7), juce::jlimit (36.0f, yB - 20, py - 18), w, 16);
                    for (int go = 0; go < 14; ++go) { bool over = false; for (const auto& o : tags) if (o.intersects (box)) { box.setY (o.getBottom() + 1); over = true; } if (! over) break; } tags.push_back (box);
                    g.setColour (col (Scr().panel, 0.9f)); g.fillPath (cut (box, 4)); text (g, n, box, f2, slotCol (l, l == h.layer ? 1.0f : 0.75f), Just::centred);
                }
                if (! peak.empty())      // how far under full scale the whole sound's loudest point stays
                {
                    float top_ = 0; for (float v : peak) top_ = juce::jmax (top_, v); const float room = juce::jmax (0.0f, -juce::Decibels::gainToDecibels (top_, -96.0f)); roomNow = top_ > 0 ? juce::jlimit (0.0f, 1.0f, room / 18.0f) : 1.0f; roomKnown = top_ > 0;
                    text (g, "Room left", R (16, 168, 120, 14), plex (10.5f), col (T().muted)); text (g, top_ <= 0 ? Str ("-") : Str (room, 1) + " dB", R (16, 182, 120, 20), mono (14), col (room < 0.2f ? T().accent : T().text));
                }
                // flags: the hit's line in ember, the others small beside it
                const float fx[4] = { x0, swing >= 0 ? xOf (swing) : -1, xOf (hit), xOf (settle) }; const char* const fn[4] = { "START", "SWING", "HIT", "SETTLE" };
                const auto at = flags();
                for (int i = 0; i < 4; ++i)
                {
                    if (fx[i] < 0) continue; const R q = at[(size_t) i]; if (i == 2) { g.setColour (col (T().accent, 0.85f)); g.fillRect (R (fx[i] - 0.7f, 18, 1.5f, yB + 26 - 18)); }
                    g.setColour (i == 2 ? col (T().accent) : col (Scr().panel)); g.fillPath (cut (q, 5)); g.setColour (col (T().gold, 0.6f)); g.strokePath (cut (q, 5), juce::PathStrokeType (0.9f));
                    text (g, fn[i], q.translated (0, 0.2f), mono (8.5f), col (i == 2 ? 0xfffaf2u : Scr().text), Just::centred);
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
                drawLoss (g);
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
                const int l = shapeAt (e.position, stretch); if (l < 0) return; grab = l; axis = 0; level0 = h.get (layerP (l, lLevel)); start0 = span[(size_t) l].start; at0 = stretch ? span[(size_t) l].end : start0; if (l != h.layer || h.focusFx >= 0) h.look (l, h.tie);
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
                if (! stretch && axis == 0 && e.getDistanceFromDragStart() < 7) return;      // a wobble does not choose the way
                if (! stretch && axis == 0) axis = std::abs (e.getDistanceFromDragStartY()) > std::abs (e.getDistanceFromDragStartX()) ? 2 : 1;      // the first way it goes is the way it stays
                if (! stretch && axis == 2)
                {
                    const int c = layerP (l, lLevel); if (! moved) start (c); const float to = juce::jlimit (control (c).lo, control (c).hi, level0 - (float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.1f : 1.0f) * 36.0f / tall());
                    h.p.setValue (c, to); moved = true; h.status = h.nodeName (l) + " at " + Str (to, 1) + " dB."; tick(); return;
                }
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
                if (moved && axis == 2 && grab >= 0 && h.get (layerP (grab, lLevel)) < level0 - 0.5f) { h.loss.shapeLost = grab; h.loss.shapeWas = juce::jlimit (0.15f, 1.0f, 1 + (level0 - 6) / 36.0f) * tall(); h.loss.shapeAt = Host::nowMs(); }
                if (moved) { if (grabFlag == 1 || grabFlag == 2) { for (int l = 0; l < kLayers; ++l) if (moving[(size_t) l]) h.p.end (layerS (l, sDelay)); } else if (grab >= 0) { if (stretch) for (int c : { layerP (grab, lD), layerP (grab, lS), layerP (grab, lR) }) h.p.end (c); else if (axis == 2) h.p.end (layerP (grab, lLevel)); else h.p.end (layerS (grab, sDelay)); } }
                if (moved && ! h.st().gesture.on && grabFlag != 3) { float last = 0; for (int l = 0; l < kLayers; ++l) if (used (h, l)) last = juce::jmax (last, spanOf (h, l).start); if (last + 0.05f >= keySeconds (h)) h.edit ([last] (State& s) { s.gesture.seconds = juce::jmin (60.0f, last + 0.5f); s.gesture.exact = false; }); }      // a plain sound is held long enough for every layer to be heard
                grab = grabFlag = -1; moved = false; key = 0; tick();
            }
            void layerMenu (int l)
            {
                juce::PopupMenu m; juce::Component::SafePointer<Screen> s (this); m.addSectionHeader (h.nodeName (l));
                m.addItem ("Change the engine...", [s, l] { if (s) openEnginePicker (s->h, *s, l); });
                m.addItem ("Start at 0", [s, l] { if (s) s->h.change (layerS (l, sDelay), 0); });
                m.addItem ("Start at the hit", [s, l] { if (s) { s->h.change (layerS (l, sFromDelay), 1); s->h.change (layerS (l, sDelay), s->delayValue (l, hitSec (s->h))); } });
                m.addItem ("Open this layer", [s, l] { if (s) { s->h.look (l, s->h.tie); s->h.p.desk.drawer = 9; s->h.remake(); } });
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
                // a card of the page: parchment or slate, the chosen one filled with the ink (bone on slate)
                const bool darkGround = (&T() == &kDark) != sel; const Col ink = col (sel ? T().panel : T().text), quiet = col (sel ? T().panel : T().muted, sel ? 0.75f : 1.0f), layerInk = col ((darkGround ? kDark : kLight).slot[l & 7]);
                const auto card = cut (r.reduced (1), 8); g.setColour (col (sel ? T().text : T().card)); g.fillPath (card); g.setColour (col (T().gold, sel ? 0.9f : 0.5f)); g.strokePath (card, juce::PathStrokeType (sel ? 1.4f : 1.0f)); diamond (g, { r.getCentreX(), 2.5f }, 3.0f, slotPage (l), slotPage (l));
                toy.draw (g, toyBox());
                const float x = 62, W = r.getWidth() - x - 4; const Str n = Str (l + 1) + " " + engineWord (h, l); text (g, n, R (x, 4, W, 18), named (n, W, 14.5f), on ? ink : quiet);
                if (on)
                {
                    int from; const int t = tieInto (from);
                    text (g, roleOf (h, l), R (x, 22, t >= 0 ? 52.0f : W, 14), fell (12.5f), layerInk); text (g, Str (juce::roundToInt (h.get (layerP (l, lLevel)))) + " dB", R (x, 41, 38, 15), mono (10), ink);
                    for (int i = 0; i < 2; ++i) { const R q = i == 0 ? mBox() : sBox(); const bool o = h.on (layerP (l, i == 0 ? lMute : lSolo)); const Col c = i == 0 ? col (T().text) : col (T().solo); g.setColour (o ? c : col (T().panel)); g.fillRect (q); g.setColour (col (o ? T().text : T().line2, o ? 0.0f : 1.0f)); g.drawRect (q, 1.0f); text (g, i == 0 ? "M" : "S", q, fell (13), o ? inkOn (c) : col (hot ? T().text : T().muted), Just::centred); }
                    if (t >= 0) { const R q = tieBox(); g.setColour (slotPage (from, 0.28f)); g.fillRoundedRectangle (q, 6); tieIcon (g, h.st().tie[(size_t) t].kind, R (q.getX() + 4, q.getY() + 2.5f, 10, 10), ink); text (g, Str (from + 1), R (q.getX() + 15, q.getY(), 11, q.getHeight()), mono (10), ink, Just::centred); }
                }
                else text (g, "+ engine", R (x, 27, W, 15), plex (11), quiet);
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

        struct Star : Ctl { explicit Star (Host& x) : Ctl (x) { setInterceptsMouseClicks (false, false); } void paint (G& g) override { star4 (g, getLocalBounds().toFloat().getCentre(), 5.5f, col (&T() == &kDark ? T().accent : T().gold)); } };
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
                g.setColour (inkEdge()); g.fillRoundedRectangle (r.withTrimmedTop (6), 14); g.setColour (col (T().panel)); g.fillRoundedRectangle (r.withTrimmedBottom (5), 14); g.setColour (k.withAlpha (0.9f)); g.drawRoundedRectangle (r.withTrimmedBottom (5).reduced (2.4f), 12, 1.4f); g.setColour (inkEdge()); g.drawRoundedRectangle (r.withTrimmedBottom (5).reduced (0.9f), 14, 2.0f);
                if (name.isNotEmpty()) { g.setColour (col (T().line2)); for (int i = 0; i < 2; ++i) for (int k = 0; k < 6; ++k) g.fillEllipse (r.getCentreX() - 15 + (float) k * 6, 6 + (float) i * 5, 1.8f, 1.8f); text (g, name, R (28, 11, 200, 24), fell (19), col (T().text)); diamondRule (g, 14, r.getWidth() - 12, 38.5f, 0.85f); }
                gilt (g, r.withTrimmedBottom (5), 14, 5, 20);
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

        struct Shape { const char* name; float a, d, s, r, curve; };      // seconds, seconds, %, seconds, %
        inline const Shape kShape[6] = { { "Impact", 0.001f, 1.2f, 0, 0.6f, 60 }, { "Tail", 0.12f, 4.0f, 0, 2.5f, 30 }, { "Swell", 1.2f, 1.5f, 80, 1.0f, -30 }, { "Pluck", 0.001f, 0.25f, 0, 0.2f, 70 }, { "Reverse", 1.6f, 0.005f, 0.0f, 0.05f, -75.0f }, { "Gate", 0.002f, 0.5f, 100, 0.03f, 0 } };
        struct Main : Page
        {
            Screen* screen = nullptr; std::array<LayerTile*, kLayers> tile {}; std::vector<std::unique_ptr<Ctl>> dyn, focus, pop; std::vector<std::unique_ptr<Ctl>>* into = &dyn; int builtH = 0, shownLayer = -1, shownEngine = -1, shownFx = -2, shownWay = -1, shownDrawer = -1;
            int way() const { int v = (h.on (layerS (h.layer, sToFx)) ? 1 : 0) + (h.on (layerS (h.layer, sToDir)) ? 2 : 0) + 4 * shownEffect(); for (int f = 0; f < kFx; ++f) v = v * 7 + h.geti (fxS (f, vLane)) * 2 + (h.on (fxOn (f)) ? 1 : 0); return v; }      // focus: the chosen layer's panel, built anew by itself; pop: what a card opened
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
                for (auto q : { R (13, 390, 300, 313), R (320, 390, 566, 313), R (893, 390, 374, 313), R (13, 709, 628, 90), R (647, 709, 620, 90) }) { q = q.translated (0, e); if (g.clipRegionIntersects (q.expanded (3).toNearestInt())) face (g, q, Face::plate, 12, col (T().panel)); }
                const Col ink = col (T().text), muted = col (T().muted); const int l = h.layer;
                g.setColour (slotPage (l)); g.fillEllipse (R (9, 9).withCentre ({ 341, 410 + e }));
                const Str t = used (h, l) ? Str (l + 1) + " " + engineWord (h, l) + ", " + (roleOf (h, l) == "hit" ? Str ("the hit") : roleOf (h, l)) : Str (l + 1) + " Empty"; text (g, t, R (352, 398 + e, 200, 22), named (t, 200, 19), ink);
                if (! used (h, l)) text (g, "Nothing in this layer yet.", R (320, 520 + e, 566, 20), plex (12), muted, Just::centred);
                else { text (g, "Shape", R (534, 428 + e, 100, 16), plex (11.5f), muted); text (g, "This layer goes to", R (534, 506 + e, 200, 16), plex (11.5f), muted); }
                const int f = shownEffect(); g.setColour (tinted (kFxTint[f])); g.fillEllipse (R (8, 8).withCentre ({ 909, 516 + e })); text (g, kEffect[f], R (918, 505 + e, 100, 22), fell (17), ink);
                static const char* const laneName[3] = { "Main", "Send A", "Send B" };
                float y = 398 + e; for (int lane = 0; lane < 3; ++lane)
                {
                    text (g, laneName[lane], R (912, y - 1, 45, 18), plex (11.5f), col (T().text2)); int at = 0;
                    for (int q = 0; q < kLayers; ++q) if (feeds (q, lane)) { g.setColour (slotPage (q)); g.fillEllipse (R (5.5f, 5.5f).withCentre ({ 915.0f + 5.6f * (float) at++, y + 20 })); }
                    y += 25.0f * (float) laneRows (lane);
                }
                text (g, "Modulators", R (23, 713 + e, 110, 22), fell (17), ink); text (g, "drag one onto a dial", R (116, 716 + e, 200, 18), plex (10.5f), muted); text (g, "Macros", R (657, 713 + e, 100, 22), fell (17), ink); diamondRule (g, 730, 1110, (float) (724 + e), 0.65f);
            }
            // does this layer's sound reach the lane: Main by its own routes, a send by its amount (or the old send of every layer)
            bool feeds (int l, int lane) const { if (h.engineOf (l) >= kEngines) return false; if (lane == 0) return toEffects (l); return h.get (layerSend (l, lane - 1)) > -59.9f || h.get (lane == 1 ? pSendA : pSendB) > -59.9f; }
            // the effects of a lane, in the order they are run
            std::vector<int> inLane (int lane) const { static const int order[10] = { xDrive, xTransient, xComp, xDelay, xAfter, xChorus, xEq, xTape, xGrain, xReverb }; std::vector<int> o; for (int f : order) if (h.geti (fxS (f, vLane)) == lane) o.push_back (f); return o; }
            int laneRows (int lane) const { return juce::jmax (1, ((int) inLane (lane).size() + 4) / 5); }
            int shownEffect() const { if (h.focusFx >= 0) return h.focusFx; for (int f = 0; f < kFx; ++f) if (h.on (fxOn (f))) return f; return xReverb; }
            int shapeNow (int l) const
            {
                const auto is = [this, l] (int k, float a, float d, float su, float r) { juce::ignoreUnused (k); return std::abs (h.get (layerP (l, lA)) - a) < 0.02f && std::abs (h.get (layerP (l, lD)) - d) < 0.05f && std::abs (h.get (layerP (l, lS)) - su) < 2.0f && std::abs (h.get (layerP (l, lR)) - r) < 0.05f; };
                for (int i = 0; i < 6; ++i) if (is (i, kShape[i].a, kShape[i].d, kShape[i].s, kShape[i].r)) return i;
                return -1;
            }
            void shapeKeys (int l, float x, float y)
            {
                Host* H = &h;
                for (int i = 0; i < 6; ++i)
                {
                    auto& b = toggle (R (x + 57.5f * (float) i, y, 54.5f, 52), "", [this, H, l, i]
                    {
                        const auto& s = kShape[i]; H->change (layerS (l, sAmpSync), 0); H->change (layerS (l, sHold), 0); H->change (layerP (l, lA), s.a); H->change (layerP (l, lD), s.d); H->change (layerP (l, lS), s.s); H->change (layerP (l, lR), s.r); H->change (layerS (l, sCurve), s.curve);
                        H->p.nameStep ("Shape"); H->audition(); H->remake();
                    }, [this, l, i] { return shapeNow (l) == i; }, Str (kShape[i].name) + ": how this layer's loudness moves over time.");
                    b.setTitle (kShape[i].name);
                    b.icon = [i] (G& g, R r, Col k)
                    {
                        const R q = r.reduced (9, 8).withTrimmedBottom (13); juce::Path p; const float x = q.getX(), y = q.getBottom(), w = q.getWidth(), t = q.getHeight(); p.startNewSubPath (x, y);
                        switch (i)
                        {
                            case 0: p.lineTo (x + 2, y - t); p.quadraticTo (x + w * 0.25f, y - t * 0.15f, x + w, y); break;
                            case 1: p.lineTo (x + w * 0.12f, y - t * 0.7f); p.quadraticTo (x + w * 0.5f, y - t * 0.2f, x + w, y); break;
                            case 2: p.cubicTo (x + w * 0.4f, y, x + w * 0.45f, y - t, x + w * 0.65f, y - t); p.quadraticTo (x + w * 0.85f, y - t, x + w, y); break;
                            case 3: p.lineTo (x + 2, y - t); p.lineTo (x + w * 0.3f, y - t * 0.1f); p.lineTo (x + w, y); break;
                            case 4: p.cubicTo (x + w * 0.6f, y, x + w * 0.9f, y - t * 0.35f, x + w * 0.96f, y - t); p.lineTo (x + w, y); break;
                            default: p.lineTo (x + 2, y - t); p.lineTo (x + w * 0.78f, y - t); p.lineTo (x + w * 0.8f, y); break;
                        }
                        g.setColour (k); g.strokePath (p, juce::PathStrokeType (1.6f));
                        ui::text (g, kShape[i].name, r.withTrimmedTop (r.getHeight() - 18), plex (11, 1), k, Just::centred);
                    };
                }
            }
            // a layer goes through filter f: the filter on, and in place of the straight way to the effects, not beside it (it would be heard twice)
            void intoFilter (int l, int f)
            {
                if (! h.on (filterS (f, gOn))) h.change (filterS (f, gOn), 1);
                if (! h.on (layerS (l, sToF1 + f))) { h.change (layerS (l, sToF1 + f), 1); if (h.on (layerS (l, sToFx))) h.change (layerS (l, sToFx), 0); h.remake(); }
            }
            void outOfFilter (int l, int f)
            {
                h.change (layerS (l, sToF1 + f), 0); if (! h.on (layerS (l, sToF1 + 1 - f)) && ! h.on (layerS (l, sToDir))) h.change (layerS (l, sToFx), 1); h.remake();
            }
            bool toEffects (int l) const { return h.on (layerS (l, sToFx)) || h.on (layerS (l, sToF1)) || h.on (layerS (l, sToF2)); }      // the filters end in the effects
            void effectsKey (int l, R r)
            {
                Host* H = &h;
                toggle (r, "Effects", [this, H, l] { const bool was = toEffects (l); for (int k : { (int) sToF1, (int) sToF2 }) if (was && H->on (layerS (l, k))) H->change (layerS (l, k), 0); H->change (layerS (l, sToFx), was ? 0.0f : 1.0f); H->remake(); }, [this, l] { return toEffects (l); }, "Send this layer to the effects, straight or through the filters.");
            }
            // the one big Filter: every layer that passes no filter goes through filter 1 (those sent Direct stay as they are)
            void filterAll()
            {
                if (! h.on (filterS (0, gOn))) h.change (filterS (0, gOn), 1);
                for (int l = 0; l < kLayers; ++l) if (h.engineOf (l) < kEngines && h.on (layerS (l, sToFx)) && ! h.on (layerS (l, sToF1)) && ! h.on (layerS (l, sToF2))) intoFilter (l, 0);
            }
            void layerPanel (int l)
            {
                Host* H = &h; const float e = extra(); const int en = h.engineOf (l);
                auto& title = button (R (348, 398 + e, 200, 22), "", [this, H] { openEnginePicker (*H, *this, H->layer); }, "Click to change this layer's engine."); title.flat = true; title.icon = [] (G&, R, Col) {};
                if (en >= kEngines) { button (R (500, 560 + e, 200, 34), "+ Choose an engine", [this, H] { openEnginePicker (*H, *this, H->layer); }); return; }
                put<ModulePill> (R (556, 398 + e, 190, 22), l, -1);
                button (R (752, 398 + e, 50, 22), "Roll", [this] { roll(); }, "New values for this layer's six source dials.");
                button (R (808, 398 + e, 68, 22), "Open >", [H] { H->p.desk.drawer = 9; H->remake(); }, "Every control of this layer, on one page.").primary = true;
                auto& toy = put<BigToy> (R (332, 428 + e, 190, 240), l); toy.corner = true;
                juce::StringArray items; int c = 0; bool redial = false;
                if (model (l, items, c, redial)) { auto& m = put<Menu> (R (332, 674 + e, 190, 21), items, [H, c] { return H->geti (c); }, [H, c, l, redial] (int v) { if (H->engineOf (l) == eFlame) pickAlgorithm (*H, l, v); else H->change (c, (float) v); if (redial) { const int en2 = H->engineOf (l); for (int d = 0; d < kDials; ++d) { const auto& i = dialInfo (en2, d, v); H->change (layerP (l, d), unwarp (i.def, i.lo, i.hi, i.centre)); } } H->audition(); H->remake(); }); m.colour = col (T().text); }
                shapeKeys (l, 534, 446 + e);
                effectsKey (l, R (534, 524 + e, 90, 22));
                toggle (R (628, 524 + e, 90, 22), "Direct", [H, l] { H->change (layerS (l, sToDir), H->on (layerS (l, sToDir)) ? 0.0f : 1.0f); H->remake(); }, [H, l] { return H->on (layerS (l, sToDir)); }, "Send this layer straight out, past the effects.");
                slider (R (534, 550 + e, 342, 19), layerP (l, lLevel), "Level", 90, T().value);
                slider (R (534, 572 + e, 342, 19), layerP (l, lPan), "Pan", 90, T().value);
                slider (R (534, 594 + e, 342, 19), layerS (l, sDelay), "Delay", 90, T().value);
                slider (R (534, 620 + e, 342, 19), layerTone (l), "Filter", 90, T().value);
                slider (R (534, 648 + e, 342, 19), layerSend (l, 0), "Send A", 90, T().value);
                slider (R (534, 672 + e, 342, 19), layerSend (l, 1), "Send B", 90, T().value);
            }
            void buildFocus()
            {
                focus.clear(); shownLayer = h.layer; shownEngine = h.engineOf (h.layer); shownWay = way(); shownFx = h.focusFx;
                if (h.p.desk.lane > 0) return;      // the lanes take this room
                into = &focus;
                layerPanel (h.layer); effectPanel (shownEffect());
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
                static const char* const chip[kFx] = { "Drive", "Chorus", "Trans.", "EQ", "Comp", "Tape", "Delay", "Grain", "After", "Reverb" };
                float y = 398 + e;
                for (int lane = 0; lane < 3; ++lane)
                {
                    const auto in = inLane (lane);
                    for (int i = 0; i < (int) in.size(); ++i)
                    {
                        const int x = in[(size_t) i];
                        auto& b = toggle (R (957.0f + 61.0f * (float) (i % 5), y + 25.0f * (float) (i / 5), 58, 22), chip[x], [H, x] { H->focusFx = x; H->remake(); }, [this, x] { return shownEffect() == x; }, Str (kEffect[x]) + (h.on (fxOn (x)) ? ": on." : ": off."));
                        b.px = 10.5f; if (! h.on (fxOn (x))) b.setAlpha (0.45f);
                    }
                    y += 25.0f * (float) laneRows (lane);
                }
                toggle (R (1022, 505 + e, 40, 22), "On", [H, f] { H->change (fxOn (f), H->on (fxOn (f)) ? 0.0f : 1.0f); H->remake(); }, [H, f] { return H->on (fxOn (f)); }, "This effect in or out of the chain.");
                put<ModulePill> (R (1066, 505 + e, 130, 22), -1, f);
                button (R (1200, 505 + e, 60, 22), "Open >", [H, f] { cryptShow (f); H->goTo (2); H->remake(); }, "Every control of this effect, and its graphs.").primary = true;
                auto& ln = put<Seg> (R (903, 532 + e, 176, 21), juce::StringArray { "Main", "Send A", "Send B" }, std::function<int()> ([H, f] { return H->geti (fxS (f, vLane)); }), std::function<void (int)> ([H, f] (int v) { H->change (fxS (f, vLane), (float) v); H->focusFx = f; H->remake(); })); ln.tip = "Which lane this effect sits on.";
                const R tat (1083, 532 + e, 177, 21);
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
                struct Six { int n; int d[6]; const char* name[6]; };
                static const Six six[kFx] = {
                    { 6, { 0, 1, 2, 3, 4, 5 }, { "Drive", "Bias", "Low keep", "Tone", "Output", "Mix" } }, { 6, { 0, 1, 2, 3, 4, 7 }, { "Voices", "Rate", "Depth", "Delay", "Feedback", "Mix" } },
                    { 6, { 0, 1, 3, 2, 4, 5 }, { "Attack", "Sustain", "Drive", "Tilt", "Output", "Mix" } }, { 6, {}, { "Band 1", "Band 2", "Band 3", "Band 5", "Band 6", "Band 7" } },
                    { 6, { 0, 1, 3, 4, 6, 18 }, { "Threshold", "Ratio", "Attack", "Release", "Makeup", "Mix" } }, { 5, { 0, 1, 2, 3, 5 }, { "Stop", "Hold", "Start", "Curve", "Mix" } },
                    { 6, { 12, 13, 14, 15, 17, 18 }, { "Feedback", "Low cut", "High cut", "Ducking", "Width", "Mix" } }, { 6, { 0, 1, 2, 3, 4, 5 }, { "Size", "Density", "Scatter", "Octaves", "Reverse", "Mix" } },
                    { 6, { 0, 1, 2, 3, 4, 5 }, { "Fade", "Smear", "Focus", "Bend", "Tilt", "Mix" } }, { 6, { 0, 1, 2, 5, 6, 7 }, { "Size", "Decay", "Pre-delay", "Early", "Motion", "Mix" } } };
                static const int band[6] = { 0, 1, 2, 4, 5, 6 };
                const auto& k = six[f];
                for (int i = 0; i < k.n; ++i)
                {
                    const float cx = 956 + 124.0f * (float) (i % 3), cy = 583 + 70.0f * (float) (i / 3) + e; const int c = f == xEq ? eqBand (band[i], 1) : fxP (f, k.d[i]);
                    auto& d = put<Dial> (R (cx - 46, cy - 30, 92, 70), c, k.name[i], own); d.rad = 19; d.nameSize = 11; d.numSize = 10.5f; d.setTitle (k.name[i]); d.tip = Str (k.name[i]) + ".";
                }
            }
            // ---- the pop-ups: the modulators, the weight's details, the takes and the files
            void closeKey (R r) { button (r, "x", [this] { h.p.desk.drawer = 0; h.remake(); }, "Close. Escape does the same."); }
            void weightPanel()
            {
                const float e = extra(); put<Drawer> (R (13, 390 + e, 344, 313), "Weight details", 3); closeKey (R (327, 400 + e, 22, 22));
                const struct { int c; const char* n; std::uint32_t k; } q[9] = { { uTailTime, "Scale", 0 }, { uTail, "Tail", 0 }, { uWidth, "Width", 0 }, { uSubDrop, "Drop", 1 }, { uSubGrit, "Grit", 1 }, { uSubDecay, "Length", 1 }, { uSubTune, "Tune", 1 }, { uPunch, "Punch", 1 }, { uClip, "Clip", 0 } };
                for (int i = 0; i < 9; ++i) slider (R (29, 436 + e + 28.0f * (float) i, 310, 20), glob (q[i].c), q[i].n, 60, q[i].k != 0 ? 0x5ea2e8 : T().accent);
            }
            void takesPanel()
            {
                Host* H = &h; const float e = extra(); put<Drawer> (R (13, 709 + e, 840, 90), "", 4);
                put<Note> (R (23, 713 + e, 56, 22), "Takes", 13.0f, col (T().text), Just::centredLeft, 0).f = fell (19);
                put<Note> (R (78, 716 + e, 180, 18), "8 performances of the whole event", 10.5f, col (T().muted), Just::centredLeft, 0);
                put<Note> (R (260, 715 + e, 44, 18), "How far", 11.5f, col (T().text2), Just::centredLeft, 0); put<Note> (R (450, 715 + e, 30, 18), "Keep", 11.5f, col (T().muted), Just::centredLeft, 0);
                put<Note> (R (408, 715 + e, 40, 18), "", 11.0f, col (T().text), Just::centredLeft, 0).live = [H] { return Str (juce::roundToInt (H->st().vary.reach)) + " %"; };
                closeKey (R (846 - 24, 713 + e, 22, 22));
                auto reach = [H] (float n) { H->edit ([n] (State& s) { s.vary.reach = std::round (n * 100); }); H->p.shop().reach = n; };
                put<Bar> (R (304, 716 + e, 100, 16), "How far the takes go from the sound", [H] { return H->st().vary.reach * 0.01f; }, [reach] (float n) { reach (n); });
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
                button (R (806, 737 + e - 24, 12, 21), "...", [H] { H->goTo (5); juce::Component::SafePointer<juce::Component> root (H->root); juce::MessageManager::callAsync ([root] { if (auto* w = dynamic_cast<Window*> (root.getComponent())) if (auto* q = dynamic_cast<Panel*> (w->page[5]->parts[1].get())) q->open (3); }); }, "All the settings of the takes, in Grimoire.");
                for (int i = 0; i < 8; ++i) put<TakeCell> (R (20.0f + 102.6f * (float) i, 737 + e, 100, 58), i);
            }
            void deliverPanel()
            {
                Host* H = &h; const float e = extra(); put<Drawer> (R (855, 709 + e, 412, 90), "", 2);
                put<Note> (R (865, 713 + e, 76, 22), "Deliver", 13.0f, col (T().text), Just::centredLeft, 0).f = fell (19);
                closeKey (R (1240, 711 + e, 22, 22));
                put<NameField> (R (944, 714 + e, 290, 20));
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
            }
            // ---- everything about the chosen layer, all of it in sight: its engine, its envelope, voices, sub and keys, the two filters, its level and
            // where it goes. No tabs and no second page (until 1.26 half of this was behind "Every setting")
            void layerPop()
            {
                Host* H = &h; const int l = h.layer, en = h.engineOf (l); const float e = extra() * 0.5f; const Col own = slotPage (l), page = col (T().value);
                put<Drawer> (R (13, 68 + e, 1254, 738), used (h, l) ? Str (l + 1) + " " + engineWord (h, l) : Str (l + 1) + " Empty", l); closeKey (R (1234, 78 + e, 22, 22));
                if (en >= kEngines) { button (R (540, 400 + e, 200, 34), "+ Choose an engine", [this, H] { openEnginePicker (*H, *this, H->layer); }); return; }
                auto head = [this] (float x, float y, const char* t) { put<Star> (R (x, y + 4, 12, 12)); put<Note> (R (x + 16, y, 150, 20), t, 13.0f, col (T().text2), Just::centredLeft, 0).f = fell (16); };
                auto dial = [this, e] (float cx, float cy, int ctl, const Str& n, Col k, const DialInfo* di = nullptr, float rad = 15, float w = 46) -> Dial& { auto& d = put<Dial> (R (cx - w * 0.5f, cy + e - rad - 9, w, 2 * rad + 34), ctl, n, k, di); d.rad = rad; d.nameSize = rad < 18 ? 10.5f : 11.5f; d.numSize = rad < 18 ? 9.5f : 10.5f; d.setTitle (n); d.tip = n + "."; return d; };
                auto part = [this, e] (R r, std::function<void (Panel&)> b) -> Panel& { auto u = std::make_unique<Panel> (h, std::vector<Panel::Tab> {}, [b] (Panel& q, int) { b (q); }); u->bare = true; auto& q = *u; deep (std::move (u), r.translated (0, e)); return q; };
                auto flip = [this, H, e] (R r, const char* n, int c, const char* tip) -> Button& { auto& b = toggle (r.translated (0, e), n, [H, c] { H->change (c, H->on (c) ? 0.0f : 1.0f); H->remake(); }, [H, c] { return H->on (c); }, tip); b.ctl = c; return b; };
                auto number = [this, e] (float x, float y, int c, const char* n, const char* tip, bool note) { auto& q = put<Num> (R (x, y + e, 87, 20), c, n, col (T().text)); q.tip = tip; if (note) q.fmt = [] (float v) { return noteName (juce::roundToInt (v)); }; };
                auto pick = [this, e] (R r, int c, juce::StringArray items, const char* tip) { auto& m = put<Menu> (r.translated (0, e), std::move (items), [this, c] { return h.geti (c); }, [this, c] (int v) { h.change (c, (float) v); }); m.ctl = c; m.arrows = false; m.tip = tip; };

                // the title line
                button (R (250, 77 + e, 104, 24), "Change engine", [this, H] { openEnginePicker (*H, *this, H->layer); }, "Another engine for this layer.");
                put<ModulePill> (R (362, 77 + e, 250, 24), l, -1);
                button (R (668, 77 + e, 56, 24), "Roll", [this] { roll(); }, "New values for the first six dials of the sound.");
                flip (R (742, 77, 60, 24), "Mute", layerP (l, lMute), "Silence this layer.").fill = col (T().mute); flip (R (808, 77, 60, 24), "Solo", layerP (l, lSolo), "Hear this layer alone.").fill = col (T().solo);

                // the engine
                head (29, 112 + e, "Sound"); part (R (29, 134, 440, 306), [l] (Panel& q) { layerSound (q, l); });
                for (int i = 0; i < kDials; ++i) { const DialInfo& di = dialInfo (en, i, h.mode (l)); const Str n = layerDialName (h, l, i); if (n.isEmpty() || n == "-") continue; auto& d = dial (65.7f + 73.3f * (float) (i % 6), 473 + 79.0f * (float) (i / 6), layerP (l, i), n, own, &di, 21, 73); if (const Str t = layerDialTip (h, l, i); t.isNotEmpty()) d.tip = t; }

                // the envelope
                head (487, 112 + e, "Envelope"); flip (R (719, 112, 72, 20), "In beats", layerS (l, sAmpSync), "The envelope's times follow the tempo."); flip (R (797, 112, 60, 20), "Loop", layerS (l, sAmpLoop), "The envelope goes round while the key is held.");
                shapeKeys (l, 487, 136 + e); part (R (487, 194, 370, 118), [l] (Panel& q) { layerEnvelope (q, l); });
                { const struct { int c; const char* n; } q[8] = { { layerS (l, sDelay), "Delay" }, { layerP (l, lA), "Attack" }, { layerS (l, sHold), "Hold" }, { layerP (l, lD), "Decay" }, { layerP (l, lS), "Sustain" }, { layerP (l, lR), "Release" }, { layerS (l, sCurve), "Curve" }, { layerS (l, sVel), "Velocity" } };
                  for (int i = 0; i < 8; ++i) dial (510 + 46.2f * (float) i, 342, q[i].c, q[i].n, own); }

                // voices, the sub under them, the keys it answers
                head (487, 390 + e, "Voices"); { const struct { int c; const char* n; } q[4] = { { layerP (l, lUniVoices), "Voices" }, { layerP (l, lUniDetune), "Detune" }, { layerP (l, lUniBlend), "Blend" }, { layerP (l, lUniWidth), "Width" } }; for (int i = 0; i < 4; ++i) dial (510 + 46.2f * (float) i, 436, q[i].c, q[i].n, own); }
                head (679, 390 + e, "Sub"); dial (702, 436, layerS (l, sSub), "Level", own); dial (748, 436, layerS (l, sSubDrive), "Drive", own);
                pick (R (775, 414, 82, 22), layerS (l, sSubShape), list (names::subShape), "The shape of the wave under the layer.");
                { auto& m = put<Menu> (R (775, 440 + e, 82, 22), juce::StringArray { "1 octave", "2 octaves", "3 octaves" }, [H, l] { return H->geti (layerS (l, sSubOct)) - 1; }, [H, l] (int v) { H->change (layerS (l, sSubOct), (float) (v + 1)); }); m.ctl = layerS (l, sSubOct); m.arrows = false; m.tip = "How far below the layer's note the sub sits."; }
                head (487, 486 + e, "Notes"); { const struct { int c; const char* n; } q[4] = { { layerP (l, lOct), "Octave" }, { layerP (l, lSemi), "Semitone" }, { layerP (l, lFine), "Fine" }, { layerP (l, lKeyFollow), "Follow" } }; for (int i = 0; i < 4; ++i) { auto& d = dial (510 + 46.2f * (float) i, 532, q[i].c, q[i].n, own); if (i == 3) d.tip = "Key follow: how far the pitch goes with the keys."; } }
                number (679, 510, layerS (l, sRoot), "Root", "The key that plays the sound as it is.", true); flip (R (770, 510, 87, 20), "Takes notes", layerS (l, sRouteNotes), "Off: this layer does not answer the keys.");
                number (679, 534, layerS (l, sKeyLo), "From", "The lowest key it answers.", true); number (770, 534, layerS (l, sKeyHi), "To", "The highest key it answers.", true);
                number (679, 558, layerS (l, sVelLo), "Softest", "The softest key it answers.", false); number (770, 558, layerS (l, sVelHi), "Loudest", "The hardest key it answers.", false);

                // the two filters, shared with every layer sent there
                for (int f = 0; f < 2; ++f)
                {
                    const float y = 112 + 194.0f * (float) f;
                    toggle (R (875, y + e, 90, 22), f == 0 ? "Filter 1" : "Filter 2", [this, H, l, f] { if (H->on (layerS (l, sToF1 + f)) && H->on (filterS (f, gOn))) outOfFilter (l, f); else intoFilter (l, f); H->remake(); }, [H, l, f] { return H->on (layerS (l, sToF1 + f)) && H->on (filterS (f, gOn)); }, "Run this layer through filter " + Str (f + 1) + ". Every layer sent there shares it.").ctl = layerS (l, sToF1 + f);
                    part (R (973, y, 278, 22), [f] (Panel& q) { layerFilter (q, f); }); const size_t first = into->size();
                    auto& view = part (R (875, y + 28, 376, 92), [f] (Panel& q) { mainFilterView (q, q.getLocalBounds().toFloat(), f); });
                    if (auto* d = dynamic_cast<Display*> (view.kids.back().get())) d->mouse = [this, l, f, was = d->mouse] (const juce::MouseEvent& m, int w) { if (w == 0 && ! m.mods.isPopupMenu()) intoFilter (l, f); was (m, w); };
                    std::vector<std::pair<int, Str>> q { { fCutoff, filterDialName (h, f, fCutoff) }, { fReso, "Reso" }, { fDrive, "Drive" }, { fOwn, filterDialName (h, f, fOwn) }, { -1, "Spread" }, { fMix, "Mix" }, { fPan, "Pan" }, { fLevel, "Level" } };
                    if (h.geti (filterS (f, gType)) != flt::stWide) q.erase (q.begin() + 4); const float step = 376.0f / (float) q.size();
                    for (size_t i = 0; i < q.size(); ++i) { auto& d = dial (875 + step * ((float) i + 0.5f), y + 150, q[i].first < 0 ? spreadP (f) : filterP (f, q[i].first), q[i].second, page, nullptr, 15, step); if (q[i].first >= 0) if (auto w = filterDialWords (h, f, q[i].first)) d.fmt = w; }
                    for (size_t k = first; k < into->size(); ++k) if (auto* v = dynamic_cast<ValueCtl*> ((*into)[k].get())) v->wake = [this, l, f] { intoFilter (l, f); };
                }
                part (R (875, 502, 376, 22), [] (Panel& q) { layerRouting (q); });
                dial (900, 556, pFilterBalance, "Balance", page).enabled = [H] { return H->geti (glob (uRouting)) > 0; }; { auto& d = dial (954, 556, layerP (l, lBalance), "F1 / F2", own); d.tip = "How this layer is shared between the two filters."; }
                flip (R (992, 546, 92, 22), "Match level", glob (uMatch), "A filter's resonance and drive do not make the sound louder."); { auto& m = put<Menu> (R (1092, 546 + e, 159, 22), list (names::over), [H] { return H->geti (glob (uDriveQuality)); }, [H] (int v) { H->change (glob (uDriveQuality), (float) v); }); m.ctl = glob (uDriveQuality); m.prefix = "Drive: "; m.tip = "How cleanly the filters' drive is worked out."; }

                // its level, and where it goes
                head (29, 608 + e, "Mix"); { const struct { int c; const char* n; } q[3] = { { layerP (l, lLevel), "Level" }, { layerP (l, lPan), "Pan" }, { layerP (l, lDrive), "Drive" } }; for (int i = 0; i < 3; ++i) dial (56 + 56.0f * (float) i, 653, q[i].c, q[i].n, own, nullptr, 16, 56); }
                head (214, 608 + e, "Goes to"); effectsKey (l, R (214, 628 + e, 86, 21)); flip (R (214, 652, 86, 21), "Direct", layerS (l, sToDir), "Send this layer straight out, past the effects.");
                { auto& b = flip (R (214, 676, 86, 21), "Also dry", layerS (l, sToFx), "Send it to the effects unfiltered too, beside the filters."); b.enabled = [H, l] { return H->on (layerS (l, sToF1)) || H->on (layerS (l, sToF2)); }; b.on = [H, l] { return H->on (layerS (l, sToFx)) && (H->on (layerS (l, sToF1)) || H->on (layerS (l, sToF2))); }; }
                { const struct { float x, w, nw; int c; const char* n; } q[5] = { { 318, 290, 50, layerSend (l, 0), "Send A" }, { 318, 290, 50, layerSend (l, 1), "Send B" }, { 626, 290, 56, pSendA, "All to A" }, { 626, 290, 56, pSendB, "All to B" }, { 934, 317, 104, layerTone (l), "This layer's filter" } };
                  for (int i = 0; i < 5; ++i) slider (R (q[i].x, 633 + 26.0f * (float) (i % 2) + e, q[i].w, 20), q[i].c, q[i].n, q[i].nw, T().value); }
                put<Note> (R (934, 659 + e, 317, 20), "Modulators, below: drag one onto a dial.", 11.0f, col (T().muted), Just::centredRight, 0);
                sourceRow (708 + e, 29, 1222);
            }
            // ---- the modulators there are, in a row, to drag onto a dial
            void sourceRow (float y, float x = 118, float wide_ = 1044)      // two rows, so that every name is whole
            {
                const auto all = stripSources(); const size_t half = (all.size() + 1) / 2; const float one = wide_ / (float) half;
                for (size_t i = 0; i < all.size(); ++i) { auto u = sourceCell (h, all[i]); u->setBounds (R (x + one * (float) (i % half), y + 38.0f * (float) (i / half), one - 2, 36).toNearestInt()); addAndMakeVisible (*u); into->push_back (std::move (u)); }
            }
            void deep (std::unique_ptr<Panel> u, R r) { u->setBounds (r.toNearestInt()); addAndMakeVisible (*u); u->make(); into->push_back (std::move (u)); }
            // ---- the envelopes, the LFOs and the rest
            void modsPop()
            {
                const float e = extra() * 0.5f;
                put<Drawer> (R (100, 76 + e, 1080, 690), "Modulators", 4); closeKey (R (1148, 86 + e, 22, 22));
                sourceRow (108 + e);
                for (int i = 0; i < 3; ++i) deep (makeModPanel (h, i), R (118, 188 + e + 191.0f * (float) i, 1044, 187));
            }
            void buildPop()      // what a key opens over the page
            {
                pop.clear(); shownDrawer = h.p.desk.drawer; if (shownDrawer < 6 || shownDrawer > 11) return; into = &pop;
                if (shownDrawer == 11) modsPop(); else if (shownDrawer == 6) weightPanel(); else if (shownDrawer == 7) takesPanel(); else if (shownDrawer == 8) deliverPanel(); else layerPop();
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
                // the everyday ones in sight; the rest under More, which is lit while anything in it changes what is heard
                button (R (244, 74, 60, 22), "Dice...", [H] { openComposer (*H); }, "Roll parts of this sound as far as you like, or compose a new one.");
                button (R (308, 74, 64, 22), "Swell...", [H] { openSwell (*H); }, "A swell made from this sound's own hit, rising into it.");
                button (R (1002, 74, 60, 22), "Rites", [H] { H->goTo (4); }, "The gesture, chords, arp, steps, stutter and flight.");
                toggle (R (1066, 74, 56, 22), "Takes", [H] { H->p.desk.drawer = H->p.desk.drawer == 7 ? 0 : 7; H->remake(); }, [H] { return H->p.desk.drawer == 7; }, "Eight performances of the whole event.");
                toggle (R (1126, 74, 58, 22), "Export", [H] { H->p.desk.drawer = H->p.desk.drawer == 8 ? 0 : 8; H->remake(); }, [H] { return H->p.desk.drawer == 8; }, "Names, formats and folder for the files.");
                toggle (R (1188, 74, 58, 22), "More...", [this, H]
                {
                    juce::PopupMenu m;
                    m.addSectionHeader ("Listen (renders and exports are not changed)");
                    m.addItem ("Behind a wall", true, H->p.behindWall.load(), [H] { H->p.behindWall = ! H->p.behindWall.load(); });
                    m.addItem ("In mono", true, H->p.inMono.load(), [H] { H->p.inMono = ! H->p.inMono.load(); });
                    m.addItem ("On a small speaker", true, H->p.smallSpeaker.load(), [H] { H->p.smallSpeaker = ! H->p.smallSpeaker.load(); });
                    m.addSectionHeader ("Play");
                    m.addItem ("Three times a second, as a game would", true, H->p.desk.autoFire, [H] { H->p.desk.autoFire = ! H->p.desk.autoFire; if (H->p.desk.autoFire) H->p.desk.loop = false; else H->p.playGesture (false); });
                    m.addItem ("Hear changes: play a new preset, engine or roll at once", true, prefs::hearChanges(), [H] { prefs::setHearChanges (! prefs::hearChanges()); });
                    m.addItem ("New take each time", true, ! H->on (glob (uSameRandom)), [H] { H->change (glob (uSameRandom), H->on (glob (uSameRandom)) ? 0.0f : 1.0f); });
                    m.addItem ("Keyboard", [H] { openKeys (*H); H->p.desk.keys = true; });
                    m.addSectionHeader ("Open");
                    m.addItem ("Send this sound to Instruments (first card; mutes the others, Epic, Bass and OTT off)", [H]
                    {
                        auto& w = H->p.shop(); if (w.all.files.empty() || ! w.allIsNew()) { H->status = "Still listening to the sound: try again in a moment."; if (! w.all.working) w.renderAll(); return; }
                        auto f = w.format; std::vector<FileItem> one { { Shop::eventName (w.name()), w.all.files[0].clip } }; Str why; const auto got = writeFiles (one, impact::folder ("Takes"), f, nullptr, why); if (got.isEmpty()) { H->status = why; return; }
                        auto& rig = H->p.impact(); auto s = rig.settings(); auto card = s.part[0]; if (! impact::loadFile (card, juce::File (got[0]))) { H->status = "Instruments could not read the file: choose WAV under Export."; return; }
                        rig.keep(); card.fx = -1; card.mute = card.solo = false; card.level = 0.5f; s.part[0] = card; for (int q = 1; q < impact::kParts; ++q) { s.part[(size_t) q].mute = true; s.part[(size_t) q].solo = false; }
                        s.epic = s.bass = s.ott = 0.0f; s.cut = 0.5f; rig.set (s); rig.setName (w.name()); rig.setOn (true);      // as it sounds here: the knobs add from there
                    });
                    if (H->p.impact().canPutBack()) m.addItem ("Put Instruments back as before that", [H] { H->p.impact().putBack(); H->status = "Instruments is as it was before the sound was sent."; });
                    m.addItem ("The effects in full (Crypt)", [H] { H->goTo (2); });
                    m.addItem ("What the macros and modulators move (Forces)", [H] { H->goTo (3); });
                    m.addItem ("How the layers move each other (Ties)", [H] { H->goTo (1); });
                    m.addSectionHeader ("Window");
                    m.addItem ("Lanes: draw pitch, level and four moving lines", true, H->p.desk.lane > 0, [H] { H->p.desk.lane = H->p.desk.lane > 0 ? 0 : 1; H->remake(); });
                    m.addItem ("Taller window: more room for the timeline", true, H->p.desk.tall, [H] { if (auto* w = dynamic_cast<Window*> (H->root)) { juce::Component::SafePointer<juce::Component> root (w); juce::MessageManager::callAsync ([root, tall = ! H->p.desk.tall] { if (auto* q = dynamic_cast<Window*> (root.getComponent())) q->setTall (tall); }); } });
                    m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (H->root).withMousePosition());
                }, [H] { return H->p.behindWall.load() || H->p.inMono.load() || H->p.smallSpeaker.load() || H->p.desk.autoFire || H->p.desk.lane > 0; }, "Listening modes, playing, the other rooms and the window.");
                auto& dw = put<DragButton> (R (28, 236 + 0, 80, 20), "Drag WAV", [H]
                {
                    auto& w = H->p.shop(); if (w.all.files.empty() || ! w.allIsNew()) { H->status = "Still listening to the sound: try again in a moment."; if (! w.all.working) w.renderAll(); return juce::StringArray(); }
                    const auto f = w.format; std::vector<FileItem> one { { Shop::eventName (w.name()), w.all.files[0].clip } }; Str why; const auto got = writeFiles (one, f.place(), f, nullptr, why); if (got.isEmpty()) H->status = why; return got;
                }); dw.tip = "Drag the whole sound out as one file."; dw.px = 11.5f;
                auto& fps = put<Menu> (R (28, 132, 76, 20), juce::StringArray { "sec", "30 fps", "60 fps" }, [H] { return H->p.desk.unit; }, [H] (int v) { H->p.desk.unit = v; }); fps.arrows = false; fps.colour = col (T().text); fps.tip = "The ruler in seconds or in frames.";
                for (int l = 0; l < kLayers; ++l) tile[(size_t) l] = &put<LayerTile> (R (21.5f + 154.7f * (float) l, 316 + e, 150, 62), l);

                // ---- the four big ones: Epic, Bass, OTT and the filter
                {
                    auto big = [this, e] (float cx, float cy, int c, const Str& n, std::uint32_t tint, int heat) { auto& d = put<Dial> (R (cx - 66, cy - 52 + e, 132, 122), c, n, col (tint)); d.heated = heat; d.rad = 38; d.numSize = 17; d.nameSize = 15; d.dragPx = 250; d.setTitle (n); d.tip = n + "."; return &d; };
                    auto whole = [] (float v) { return Str (juce::roundToInt (v)); };
                    big (90, 452, glob (uEpic), "Epic", T().accent, 1)->num = whole;
                    big (236, 452, glob (uBass), "Bass", 0x5ea2e8, 2)->num = whole;
                    big (90, 578, glob (uWeight), "OTT", T().slot[2], 0);
                    big (236, 578, filterP (0, fCutoff), "Filter", T().slot[7], 0)->wake = [this] { filterAll(); };
                    button (R (96, 674 + e, 134, 22), "Weight details", [H] { H->p.desk.drawer = H->p.desk.drawer == 6 ? 0 : 6; H->remake(); }, "Tail, scale, width, drop, grit, length, clip, punch and tune.");
                }
                // ---- macros
                for (int m = 0; m < 8; ++m)
                {
                    const auto& nm = h.st().macroName[(size_t) m]; const Str n = nm[0] ? Str (nm.data()) : Str (control (pMacros + m).name).fromLastOccurrenceOf (" ", false, false);
                    auto& d = put<Dial> (R (652.0f + 76.0f * (float) m, 727 + e, 74, 66), pMacros + m, n, col (T().value)); d.rad = 17; d.numSize = 10; d.nameSize = 11; d.setTitle (n); d.tip = n + ".";
                }
                button (R (1150, 712 + e, 108, 18), "What they move", [H] { H->goTo (3); }, "What each macro moves: Forces.");
                // ---- modulators to drag from
                {
                    static const int few[7] = { mEnv1 + 1, mEnv1 + 2, mLfo1, mLfo1 + 1, mRnd1, mSeq1, mVel };
                    for (int i = 0; i < 7; ++i) { auto u = sourceCell (h, few[i]); u->setBounds (R (23.0f + 75.0f * (float) i, 741 + e, 73, 40).toNearestInt()); addAndMakeVisible (*u); dyn.push_back (std::move (u)); }
                    button (R (551, 741 + e, 86, 40), "Edit...", [H] { H->p.desk.drawer = H->p.desk.drawer == 11 ? 0 : 11; H->remake(); }, "Every envelope, LFO and other modulator: edit them, or drag one onto a dial.");
                }

                if (h.p.desk.lane > 0) moveStrip (e);      // last: it lies over the middle panels
                for (auto& c : dyn) c->tick(); buildFocus(); buildPop();
            }
            void tick() override
            {
                if (dyn.empty() || getHeight() != builtH) build();
                const bool held = juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown();      // never rebuilt under a drag: it would lose its control
                if (! held && (h.layer != shownLayer || h.engineOf (h.layer) != shownEngine || h.focusFx != shownFx || way() != shownWay)) { buildFocus(); buildPop(); repaint(); } else if (! held && h.p.desk.drawer != shownDrawer) buildPop();
                for (auto& c : dyn) c->tick(); for (auto& c : focus) c->tick(); for (auto& c : pop) c->tick();
                const auto now = stir (stir (0, h.st().vary.reach), (float) roleOf (h, h.layer).hashCode()); if (now != drawn) { drawn = now; repaint (320, 390 + (int) extra(), 480, 40); repaint (0, 705 + (int) extra(), 460, 34); }
                int dots = 0; for (int l = 0; l < kLayers; ++l) for (int k = 0; k < 3; ++k) dots = dots * 2 + (feeds (l, k) ? 1 : 0); if (dots != shownDots) { shownDots = dots; repaint (893, 390 + (int) extra(), 66, 140); }
            }
            std::uint64_t drawn = 0; int shownDots = -1;
        };
    }

    std::unique_ptr<Page> makeMain (Host& h) { return std::make_unique<Main> (h); }
    int mainLayerAt (Page& page, int x, int y)
    {
        if (auto* m = dynamic_cast<Main*> (&page)) for (int l = 0; l < kLayers; ++l) if (m->tile[(size_t) l] != nullptr && m->tile[(size_t) l]->getBounds().contains (x, y)) return l;
        return -1;
    }
}
