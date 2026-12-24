// Conclave: the Surround panel, over any page. Place: the room from above, every layer where it is heard from now, dragged by hand. Levels: every layer in numbers, and what each speaker gets.
#include "ConclaveEditor.h"

namespace cnc::ui
{
    namespace
    {
        bool turnAll = false;                                                               // dragging one layer turns all of them
        enum Where { wAngle, wDistance, wWidth, wLfe };
        int placeOf (int l, Where w)
        {
#if CONCLAVE_FX
            if (l == kInput) return inputS (w == wAngle ? iAzimuth : w == wDistance ? iDistance : w == wWidth ? iWidth : iLfe);
#endif
            return layerS (l, w == wAngle ? sAzimuth : w == wDistance ? sDistance : w == wWidth ? sWidth : sLfe);
        }
        int chosen (Host& h) { return h.onInput ? kInput : h.layer; }
        void choose (Host& h, int l) { if (l == kInput) h.lookInput(); else { h.onInput = false; h.look (l, h.tie); } }
        Str angleText (float v) { const int a = juce::roundToInt (std::abs (v)); return Str (a) + juce::String::fromUTF8 ("\xc2\xb0") + (a == 0 || a == 180 ? "" : v < 0 ? " L" : " R"); }
        Str metres (float v) { return Str (v, 1) + " m"; } Str widthText (float v) { return Str (juce::roundToInt (v)) + juce::String::fromUTF8 ("\xc2\xb0"); } Str lowText (float v) { return v <= -59.95f ? Str ("off") : show (v, "dB", 0, true); }
        const char* const kSpeaker[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lb", "Rb" };
        bool has (int outputs, int c) { return outputs >= 8 || (outputs == 6 && c < 6) || c < 2; }
        float speakerAt (int outputs, int c) { static const float seven[8] = { -30, 30, 0, 0, -90, 90, -145, 145 }; return outputs == 6 && c == 4 ? -110.0f : outputs == 6 && c == 5 ? 110.0f : seven[c]; }

        struct Room : Ctl
        {
            explicit Room (Host& x) : Ctl (x) { setOpaque (true); setWantsKeyboardFocus (true); setTitle ("The room from above"); tip = "Drag a layer round you, nearer or farther. Arrows move the chosen one, double-click puts it back in front."; }
            static constexpr float kNear = 0.17f; float rad() const { return 108; } P2 mid() const { return { (float) getWidth() / 2, (float) getHeight() / 2 + 3 }; }
            P2 spot (float angle, float distance) const { const float a = juce::degreesToRadians (angle), r = rad() * (kNear + (1 - kNear) * std::log (juce::jlimit (1.0f, 8.0f, distance)) / std::log (8.0f)); return mid() + P2 (std::sin (a) * r, -std::cos (a) * r); }
            void polar (P2 q, float& angle, float& distance) const { const auto d = q - mid(); angle = juce::radiansToDegrees (std::atan2 (d.x, -d.y)); distance = std::exp (juce::jlimit (0.0f, 1.0f, (d.getDistanceFromOrigin() / rad() - kNear) / (1 - kNear)) * std::log (8.0f)); }
            View::Spot now (int l) const        // where it is heard from; with no sound, where the dials put it
            {
                if (h.sounding && held < 0) return h.v.spot[(size_t) l]; View::Spot s { h.get (placeOf (l, wAngle)), h.get (placeOf (l, wDistance)), h.get (placeOf (l, wWidth)), 0 };
                if (l < kLayers && h.on (glob (uFollowPad))) { float x, y; padLayer (l, x, y); const float dx = x - h.get (pPadX), dy = y - h.get (pPadY), far = std::sqrt (dx * dx + dy * dy); s.distance = 1 + 3 * far; if (far > 1e-4f) s.angle += juce::radiansToDegrees (std::atan2 (dx, dy)); } return s;
            }
            bool there (int l) const { return h.engineOf (l) < kEngines; }
            void paint (G& g) override
            {
                const auto r = getLocalBounds().toFloat(); g.fillAll (col (T().panel)); plate (g, r, false); const P2 m = mid(); const float R0 = rad(); const int out = h.v.outputs, sel = chosen (h); const float quiet = out > 2 ? 1.0f : 0.55f;
                for (float d : { 1.0f, 2.0f, 4.0f, 8.0f }) { const float q = m.y - spot (0, d).y; g.setColour (col (kDark.line2, d == 8 ? 0.9f : 0.5f)); g.drawEllipse (R (2 * q, 2 * q).withCentre (m), d == 8 ? 1.2f : 0.7f); if (d > 1) { const P2 t = spot (-52, d); text (g, Str ((int) d) + " m", R (28, 12).withCentre (t.translated (d == 8 ? -15.0f : 0.0f, d == 8 ? -8.0f : 0.0f)), plex (10), col (kDark.muted), Just::centred); } }
                { juce::Path e; e.addTriangle (m.x - 3.5f, m.y - 6, m.x + 3.5f, m.y - 6, m.x, m.y - 12); g.setColour (col (kDark.text2)); g.fillPath (e); g.drawEllipse (R (13, 13).withCentre (m), 1.4f); }     // you, looking to the front
                for (int c = 0; c < 8; ++c)         // the speakers, each with its level
                {
                    if (! has (out, c)) continue; const float lv = h.sounding ? juce::jlimit (0.0f, 1.0f, 1 + juce::Decibels::gainToDecibels (h.v.speaker[(size_t) c], -48.0f) / 48) : 0; const float a = juce::degreesToRadians (speakerAt (out, c)); const P2 q = c == 3 ? P2 (r.getRight() - 30, r.getBottom() - 22) : m + P2 (std::sin (a) * (R0 + 21), -std::cos (a) * (R0 + 15));
                    const R b = R (28, 21).withCentre (q); g.setColour (col (kDark.panel)); g.fillPath (tile (b, 3)); g.setColour (col (kDark.meter, 0.14f + 0.25f * lv)); g.fillPath (tile (b, 3)); g.setColour (col (kDark.line2)); g.strokePath (tile (b, 3), juce::PathStrokeType (1)); text (g, kSpeaker[c], b.withTrimmedBottom (5), plex (11, 2), col (kDark.text), Just::centred); meterRow (g, R (b.getX() + 4, b.getBottom() - 6, 20, 3), lv, col (kDark.meter), 7);
                }
                for (int pass = 0; pass < 2; ++pass) for (int l = 0; l < kNodes; ++l)
                {
                    if (! there (l) || (l == sel) != (pass == 1)) continue; const auto s = now (l); const P2 c = spot (s.angle, s.distance), set = spot (h.get (placeOf (l, wAngle)), h.get (placeOf (l, wDistance))); const bool mute = h.on (h.muteOf (l)); const float a = (mute ? 0.4f : 1.0f) * quiet, lv = h.sounding && ! mute ? juce::jlimit (0.0f, 1.0f, 1 + juce::Decibels::gainToDecibels (s.level, -48.0f) / 48) : 0; const Col k = slotCol (l, a);
                    if (s.width > 2) { juce::Path w; const float q = c.getDistanceFrom (m), half = juce::degreesToRadians (s.width / 2), at = juce::degreesToRadians (s.angle); w.addCentredArc (m.x, m.y, q, q, 0, at - half, at + half, true); g.setColour (k.withMultipliedAlpha (l == sel ? 0.5f : 0.22f)); g.strokePath (w, juce::PathStrokeType (l == sel ? 6.0f : 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
                    if (set.getDistanceFrom (c) > 5 && ! (l < kLayers && h.on (glob (uFollowPad)))) { g.setColour (k.withMultipliedAlpha (0.6f)); const float dash[] = { 2, 3 }; g.drawDashedLine ({ set, c }, dash, 2, 1); g.drawEllipse (R (9, 9).withCentre (set), 1.2f); }     // where the dials have it; the modulators took it from there
                    halo (g, c, 20, k, 0.1f + 0.9f * lv); g.setColour (col (kDark.inset)); g.fillEllipse (R (22, 22).withCentre (c)); if (l == sel) { g.setColour (k.withMultipliedAlpha (0.3f)); g.fillEllipse (R (22, 22).withCentre (c)); } g.setColour (k); g.drawEllipse (R (22, 22).withCentre (c), l == sel ? 2.4f : 1.6f); text (g, h.num (l), R (22, 22).withCentre (c), plex (12, 2), col (kDark.text, a), Just::centred);
                }
                if (out <= 2) { text (g, "This track is stereo:", R (8, r.getBottom() - 34, 130, 14), plex (11), col (kDark.text2)); text (g, "Pan places the layers", R (8, r.getBottom() - 20, 130, 14), plex (11), col (kDark.muted)); }
                ring (g, r);
            }
            int at (P2 q) const { int best = -1; float d = 17; for (int l = 0; l < kNodes; ++l) if (there (l)) { const auto s = now (l); if (const float e = spot (s.angle, s.distance).getDistanceFrom (q) - (l == chosen (h) ? 3.0f : 0.0f); e < d) { d = e; best = l; } } return best; }
            int dropAt (P2 q) const override { const int l = at (q); return l < 0 ? -1 : placeOf (l, wAngle); }
            void tick() override
            {
                if (h.sounding || was) { was = h.sounding; repaint(); return; } float s = (float) h.v.outputs + 10 * (float) chosen (h); for (int l = 0; l < kNodes; ++l) s = s * 1.31f + h.get (placeOf (l, wAngle)) + 7 * h.get (placeOf (l, wDistance)) + 3 * h.get (placeOf (l, wWidth)) + (float) h.engineOf (l) + (h.on (h.muteOf (l)) ? 100.0f : 0.0f); s += h.get (pPadX) * 3 + h.get (pPadY) * 5 + h.get (glob (uFollowPad)); if (s != sum) { sum = s; repaint(); }
            }
            void say (int l) { h.status = h.nodeName (l) + ": " + angleText (h.get (placeOf (l, wAngle))) + ", " + metres (h.get (placeOf (l, wDistance))) + (follows (l) ? ". It follows the mix pad: only the angle is added." : "."); }
            bool follows (int l) const { return l < kLayers && h.on (glob (uFollowPad)); }
            void mouseDown (const juce::MouseEvent& e) override
            {
                const int l = at (e.position); if (l < 0) return; choose (h, l); if (e.mods.isPopupMenu()) { ctlMenu (placeOf (l, wAngle), {}); return; }
                grab = {}; polar (e.position, grab.angle, grab.distance); for (int i = 0; i < kNodes; ++i) first[(size_t) i] = h.get (placeOf (i, wAngle)); held = l; h.touched = placeOf (l, wAngle); each ([this] (int i) { h.p.begin (placeOf (i, wAngle)); }); h.p.begin (placeOf (l, wDistance)); farFirst = h.get (placeOf (l, wDistance));
            }
            void mouseDrag (const juce::MouseEvent& e) override
            {
                if (held < 0 || e.getDistanceFromDragStart() < 2) return; float a, d; polar (e.position, a, d); each ([&] (int i) { h.p.setValue (placeOf (i, wAngle), wrap (first[(size_t) i] + a - grab.angle)); });
                if (! follows (held)) h.p.setValue (placeOf (held, wDistance), juce::jlimit (1.0f, 8.0f, farFirst * d / grab.distance)); say (held); repaint();
            }
            void mouseUp (const juce::MouseEvent&) override { if (held < 0) return; each ([this] (int i) { h.p.end (placeOf (i, wAngle)); }); h.p.end (placeOf (held, wDistance)); held = -1; repaint(); }
            void mouseDoubleClick (const juce::MouseEvent& e) override { const int l = at (e.position); if (l < 0) return; for (auto w : { wAngle, wDistance }) h.change (placeOf (l, w), control (placeOf (l, w)).def); say (l); }
            bool keyPressed (const juce::KeyPress& k) override
            {
                const int l = chosen (h), x = k.isKeyCode (juce::KeyPress::rightKey) ? 1 : k.isKeyCode (juce::KeyPress::leftKey) ? -1 : 0, y = k.isKeyCode (juce::KeyPress::upKey) ? 1 : k.isKeyCode (juce::KeyPress::downKey) ? -1 : 0; if ((x == 0 && y == 0) || ! there (l)) return false; const float by = k.getModifiers().isShiftDown() ? 1.0f : 5.0f;
                if (x != 0) h.change (placeOf (l, wAngle), wrap (h.get (placeOf (l, wAngle)) + by * (float) x)); if (y != 0) h.change (placeOf (l, wDistance), juce::jlimit (1.0f, 8.0f, h.get (placeOf (l, wDistance)) + 0.05f * by * (float) y)); say (l); repaint(); return true;
            }
        private:
            template <class F> void each (F&& f) { if (! turnAll) { f (held); return; } for (int i = 0; i < kNodes; ++i) if (there (i)) f (i); }
            static float wrap (float a) { return a - 360 * std::floor ((a + 180) / 360); }
            int held = -1; View::Spot grab; std::array<float, kNodes> first {}; float farFirst = 2, sum = -1; bool was = false;
        };
    }

    void openSurround (Host& h)
    {
        const Col a = col (T().accent); sheet (h, R (432, 116, 415, 446), { { "Place", a }, { "Levels", a } }, [] (Panel& p, int tab)
        {
            Host& h = p.h; const int l = chosen (h); const Col m = col (T().muted), k = slotPage (l); sheetHead (p, "Surround", tab == 0 ? "seen from above" : "every layer in numbers");
            const bool ok = h.engineOf (l) < kEngines; auto alive = [ok] { return ok; };
            if (tab == 0)
            {
                p.seg (R (196, 36, 132, 21), { "Stereo", "5.1", "7.1" }, [&h] { return h.v.outputs >= 8 ? 2 : h.v.outputs == 6 ? 1 : 0; }, [&h] (int) { h.status = "The track sets this: give it 6 or 8 channels in the host, and the layers have a place."; }).tip = "What the track is now. The host sets it.";
                auto& low = p.button (R (334, 36, 42, 21), "LFE", [&h, l] { const int c = placeOf (l, wLfe); h.change (c, h.get (c) <= -59.95f ? 0.0f : -60.0f); }); low.on = [&h, l] { return h.get (placeOf (l, wLfe)) > -59.95f; }; low.enabled = alive; low.tip = "Sends the low end of the chosen layer to the LFE as well. Nothing goes there unasked.";
                p.add<Room> (R (8, 64, 399, 290));
                p.note (R (8, 360, 84, 17), h.nodeName (l), k, 12.5f, Just::centred, 1); p.note (R (8, 377, 84, 14), "Layer", m, 11, Just::centred);
                const Where w[4] = { wAngle, wDistance, wWidth, wLfe }; const char* n[4] = { "Angle", "Distance", "Width", "To LFE" }; std::function<Str (float)> f[4] = { angleText, metres, widthText, lowText };
                for (int i = 0; i < 4; ++i) { auto& q = p.add<Quiet> (R (92 + 78.7f * (float) i, 360, 78.7f, 34), placeOf (l, w[i]), n[i], k); q.fmt = f[i]; q.last = i == 3; q.enabled = alive; }
                p.toggle (R (8, 412, 129, 23), "Follow mix pad", glob (uFollowPad)).tip = "Each layer is heard from where it lies on the mix pad, seen from the pad's point."; p.toggle (R (143, 412, 129, 23), "Far is duller", glob (uFarDull)).tip = "Beyond 2 m a layer loses highs, as in air."; auto& t = p.button (R (278, 412, 129, 23), "Turn all", [] { turnAll = ! turnAll; }); t.on = [] { return turnAll; }; t.tip = "While this is on, dragging one layer turns the whole room.";
                return;
            }
            const float top = 82, rowH = kFxBuild ? 21.5f : 24; auto& d = p.display (R (8, 62, 399, 20 + rowH * (float) kNodes + 2), [&h, rowH] (G& g, R r)
            {
                const struct { const char* n; float x, w; } hd[] = { { "Layer", 10, 80 }, { "Angle", 104, 54 }, { "Distance", 164, 56 }, { "Width", 232, 90 }, { "LFE", 344, 48 } }; for (auto& q : hd) text (g, q.n, R (r.getX() + q.x, r.getY() + 3, q.w, 15), plex (11), col (kDark.muted), q.x > 100 && q.x < 200 ? Just::centredRight : q.x > 300 ? Just::centredRight : Just::centredLeft);
                for (int i = 0; i < kNodes; ++i) { const R q (r.getX() + 2, r.getY() + 20 + rowH * (float) i, r.getWidth() - 4, rowH - 1); const float a = h.engineOf (i) < kEngines ? 1.0f : 0.4f; if (i == chosen (h)) { g.setColour (slotCol (i, 0.22f)); g.fillRect (q); } g.setColour (slotCol (i, a)); g.fillRect (q.withWidth (2.5f)); text (g, h.nodeName (i), q.withTrimmedLeft (9).withWidth (92), plex (12, 1), col (kDark.text, a)); }
            }); d.grid = false; d.mouse = [&h, rowH] (const juce::MouseEvent& e, int w) { if (w == 0) choose (h, juce::jlimit (0, kNodes - 1, (int) ((e.position.y - 20) / rowH))); };
            for (int i = 0; i < kNodes; ++i)
            {
                if (h.engineOf (i) >= kEngines) continue; const float y = top + rowH * (float) i; auto num = [&] (float x, float w, Where v, std::function<Str (float)> f) { auto& n = p.add<Num> (R (x, y, w, rowH - 2), placeOf (i, v), "", slotCol (i)); n.fmt = f; };
                num (110, 58, wAngle, angleText); num (172, 60, wDistance, metres); auto& s = p.add<Slider> (R (238, y, 100, rowH - 2), placeOf (i, wWidth), "Width", slotCol (i)); s.setTitle ("Width of " + h.nodeName (i)); num (344, 62, wLfe, lowText);
            }
            const float y0 = top + rowH * (float) kNodes + 8; p.display (R (8, y0, 399, 438 - y0), [&h] (G& g, R r)
            {
                static const int order[8] = { 6, 4, 0, 2, 1, 5, 7, 3 }; const int out = h.v.outputs; const float w = r.getWidth() / 8;
                for (int i = 0; i < 8; ++i)
                {
                    const int c = order[i]; const bool on = has (out, c); const float db = h.sounding && on ? juce::Decibels::gainToDecibels (h.v.speaker[(size_t) c], -60.0f) : -60.0f, lv = juce::jlimit (0.0f, 1.0f, 1 + db / 48); const R b (r.getX() + w * (float) i + w / 2 - 8, r.getY() + 10, 16, r.getHeight() - 46); g.setColour (col (kDark.panel, on ? 1.0f : 0.5f)); g.fillRect (b); g.setColour (col (db > -1 ? kDark.mute : kDark.meter)); g.fillRect (b.withTop (b.getBottom() - b.getHeight() * lv)); g.setColour (col (kDark.line2, on ? 1.0f : 0.5f)); g.drawRect (b, 1);
                    text (g, kSpeaker[c], R (r.getX() + w * (float) i, b.getBottom() + 3, w, 15), plex (12, 2), col (kDark.text, on ? 1.0f : 0.4f), Just::centred); text (g, ! on ? "none" : db <= -59.9f ? "silent" : Str (juce::roundToInt (db)) + " dB", R (r.getX() + w * (float) i, b.getBottom() + 17, w, 14), plex (10.5f), col (kDark.muted), Just::centred);
                }
            }).grid = false;
        }, 0);
    }
}
