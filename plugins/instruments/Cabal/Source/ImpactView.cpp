// Impact's window (the drawing of docs/mockups/cabal/panels.mjs). One component: it draws everything and takes the mouse itself.
#include "ImpactView.h"
#include "CabalToys.h"

namespace cnc::ui
{
    namespace
    {
        namespace im = cnc::impact;
        constexpr int kSlot[im::kParts] = { 2, 1, 0, 7 };                     // the parts' colours: yellow, blue, rose, green
        constexpr int kToy[im::kParts] = { 3, 4, 8, 10 };                     // Iron, Strings, Idol, Legion
        const char* const kInstrument[6] = { "Impact", "Whoosh", "Creature", "Machine", "Magic", "World" };

        class Front : public juce::Component, private juce::Timer
        {
        public:
            Front (CabalProcessor& q, std::function<void()> w, std::function<void (bool)> t) : p (q), rig (q.impact()), workshop (std::move (w)), theme (std::move (t))
            {
                setSize (1280, 820); setOpaque (true); setWantsKeyboardFocus (true); setTitle ("Cabal Impact");
                set = rig.settings(); rig.setOn (true); startTimerHz (30);
            }
            ~Front() override { setLookAndFeel (nullptr); }

        private:
            // ---------- where everything is
            static R card (int q) { return { 20.0f + 312.0f * (float) q, 358, 304, 250 }; }
            static P2 knobAt (int q, int j) { return { card (q).getX() + 92 + 120.0f * (float) j, 558 }; }
            static P2 bigAt (int k) { return { 128.0f + 205.0f * (float) k, 678 }; }
            static R muteKey (int q, int solo) { return { card (q).getX() + 230 + 32.0f * (float) solo, 372, 26, 26 }; }
            static R sourceKey (int q, int which) { const float x = card (q).getX(); return which < 0 ? R (x + 14, 508, 24, 26) : which > 0 ? R (x + 266, 508, 24, 26) : R (x + 42, 508, 220, 26); }
            const R wsKey { 1022, 16, 178, 36 }, gearKey { 1212, 16, 46, 36 }, prevKey { 20, 70, 36, 34 }, nameKey { 62, 70, 250, 34 }, nextKey { 318, 70, 36, 34 }, saveKey { 362, 70, 80, 34 }, diceKey { 448, 70, 110, 34 },
                    screen { 20, 114, 1240, 232 }, playKey { 20, 766, 150, 40 }, takesKey { 180, 766, 110, 40 }, farTrack { 400, 777, 240, 20 }, dragKey { 1020, 766, 110, 40 }, exportKey { 1140, 766, 120, 40 };

            // ---------- drawing
            void key (G& g, R r, const Str& s, bool on = false, const juce::Font* f = nullptr)
            {
                const bool hot = r.contains (mouse) && ! dragging();
                g.setColour (on ? col (T().accent) : col (T().text, hot ? 0.08f : 0.0f)); g.fillRoundedRectangle (r, 6);
                g.setColour (col (on ? T().accent : T().line)); g.drawRoundedRectangle (r.reduced (0.5f), 6, 1);
                text (g, s, r, f != nullptr ? *f : fell (15), on ? inkOn (col (T().accent)) : col (T().text), Just::centred);
            }
            void knob (G& g, P2 c, float rad, float v, const Str& name, Col k, bool big)
            {
                const float from = juce::MathConstants<float>::pi * 1.25f, span = juce::MathConstants<float>::pi * 1.5f, w = big ? 5.0f : 3.0f;
                const auto arc = [&] (float to) { juce::Path a; a.addCentredArc (c.x, c.y, rad, rad, 0, from, to, true); return a; };
                g.setColour (k.withAlpha (0.10f)); g.fillEllipse (R (c.x, c.y, 0, 0).expanded (rad - 5));
                g.setColour (col (T().line)); g.strokePath (arc (from + span), juce::PathStrokeType (w));
                g.setColour (k); g.strokePath (arc (from + span * juce::jmax (0.001f, v)), juce::PathStrokeType (w));
                const float a = from + span * v; g.setColour (col (T().text)); g.fillEllipse (R (c.x + rad * std::sin (a), c.y - rad * std::cos (a), 0, 0).expanded (big ? 5.0f : 3.5f));
                if (big) text (g, Str (juce::roundToInt (v * 100)), R (c.x - 30, c.y - 10, 60, 20), mono (15), col (T().text), Just::centred);
                text (g, name, R (c.x - 60, c.y + rad + 9, 120, 18), fell (big ? 15.0f : 12.0f).withExtraKerningFactor (0.14f), col (T().text), Just::centred);
            }
            void paint (G& g) override
            {
                g.fillAll (col (T().bg));
                text (g, "Audio Summoner . Rite", R (24, 8, 180, 14), fell (12).withExtraKerningFactor (0.06f), col (T().text));
                text (g, "CABAL", R (22, 20, 190, 36), fell (36).withExtraKerningFactor (0.06f), col (T().text));
                for (int i = 0; i < 6; ++i)
                {
                    const R r (232 + 112.0f * (float) i, 18, 108, 36);
                    text (g, kInstrument[i], r, fell (22).withExtraKerningFactor (0.06f), i == 0 ? col (T().accent) : col (T().muted, 0.55f), Just::centred);
                    if (i == 0) { g.setColour (col (T().accent)); g.fillRect (r.withTrimmedTop (r.getHeight() - 3)); }
                }
                key (g, wsKey, "Open the Workshop"); key (g, gearKey, "");
                {
                    const P2 c = gearKey.getCentre(); g.setColour (col (T().text)); juce::Path cog; cog.addEllipse (R (c.x, c.y, 0, 0).expanded (5.5f)); g.strokePath (cog, juce::PathStrokeType (2.4f));
                    for (int i = 0; i < 8; ++i) { const float a = juce::MathConstants<float>::twoPi * (float) i / 8.0f; g.drawLine (c.x + 6.0f * std::cos (a), c.y + 6.0f * std::sin (a), c.x + 9.0f * std::cos (a), c.y + 9.0f * std::sin (a), 2.6f); }
                }
                const auto nf = fell (19), pf = plex (14);
                key (g, prevKey, "<"); key (g, nameKey, rig.name() + (edited() ? " *" : ""), false, &nf); key (g, nextKey, ">"); key (g, saveKey, "Save"); key (g, diceKey, "Surprise me");
                if (note.isNotEmpty()) text (g, note, R (576, 70, 684, 34), pf, col (T().muted), Just::centredRight);
                paintScreen (g);
                for (int q = 0; q < im::kParts; ++q) paintCard (g, q);
                g.setColour (col (T().panel)); g.fillRoundedRectangle (R (20, 620, 1240, 136), 14); g.setColour (col (T().line)); g.drawRoundedRectangle (R (20, 620, 1240, 136).reduced (0.5f), 14, 1);
                const std::uint32_t tint[im::kBig] = { T().accent, T().slot[2], T().slot[0], T().accent, T().slot[7], T().slot[1] };
                for (int k = 0; k < im::kBig; ++k) knob (g, bigAt (k), 36, set.big[(size_t) k], im::kBigName[k], col (tint[k]), true);
                const auto big = fell (19);
                key (g, playKey, "Play", true, &big); key (g, takesKey, "8 Takes"); key (g, dragKey, "Drag WAV"); key (g, exportKey, "Export");
                text (g, "Distance", R (322, 777, 72, 18), fell (15), col (T().muted));
                const float far = std::log (set.distance) / std::log (50.0f), x = farTrack.getX() + far * farTrack.getWidth();
                g.setColour (col (T().line)); g.fillRoundedRectangle (farTrack.withSizeKeepingCentre (240, 4), 2); g.setColour (col (T().accent)); g.fillRect (R (farTrack.getX(), 785, x - farTrack.getX(), 4));
                g.setColour (col (T().text)); g.fillEllipse (R (x, 787, 0, 0).expanded (8));
                text (g, Str (juce::roundToInt (set.distance)) + " m", R (654, 777, 60, 20), mono (13), col (T().text));
                if (shown != nullptr) text (g, "peak " + Str (shown->peakDb, 1) + " dB  .  loudest " + Str (shown->loudDb, 1) + " dB", R (730, 777, 280, 20), mono (12), col (T().muted), Just::centredRight);
            }
            void paintScreen (G& g)
            {
                g.setColour (col (Scr().inset)); g.fillRoundedRectangle (screen, 14);
                const float x0 = screen.getX() + 40, wide_ = 1170, mid = screen.getCentreY(), half = 100;
                if (shown == nullptr) { text (g, "Making the hit...", screen, plex (14), col (Scr().muted), Just::centred); return; }
                const double secs = shown->seconds(); const double every = secs > 3.0 ? 1.0 : 0.5;
                for (double s = every; s < secs; s += every)
                {
                    const float x = x0 + (float) (s / secs) * wide_; g.setColour (col (Scr().text, 0.08f)); g.fillRect (R (x, screen.getY() + 14, 1, 204));
                    text (g, Str (s, 1) + " s", R (x + 5, screen.getBottom() - 20, 60, 14), plex (11), col (Scr().muted));
                }
                const int order[im::kParts] = { im::pBoom, im::pBody, im::pDebris, im::pCrack }; const float alpha[im::kParts] = { 0.95f, 0.65f, 0.5f, 0.6f };
                for (int q : order)
                {
                    const auto& s = shown->shape[(size_t) q]; juce::Path path; path.startNewSubPath (x0, mid);
                    for (int i = 0; i < im::kBins; ++i) path.lineTo (x0 + wide_ * (float) i / im::kBins, mid - juce::jmax (0.4f, half * std::sqrt (s[(size_t) i])));
                    for (int i = im::kBins; --i >= 0;) path.lineTo (x0 + wide_ * (float) i / im::kBins, mid + juce::jmax (0.4f, half * std::sqrt (s[(size_t) i])));
                    path.closeSubPath(); g.setColour (col (Scr().slot[kSlot[q]], alpha[q])); g.fillPath (path);
                }
                g.setColour (col (T().accent)); g.fillRect (R (x0, screen.getY() + 14, 2, 204)); text (g, "HIT", R (x0 + 8, screen.getY() + 12, 40, 14), plex (12), col (T().accent));
                if (const float at = rig.position(); at >= 0) { g.setColour (col (Scr().text, 0.7f)); g.fillRect (R (x0 + at * wide_, screen.getY() + 14, 1.5f, 204)); }
                if (! rig.ready()) text (g, "making the hit...", R (screen.getRight() - 180, screen.getY() + 12, 164, 16), plex (12), col (Scr().muted), Just::centredRight);
                const auto h = tailHandle(); g.setColour (col (Scr().text)); g.fillEllipse (R (h.x, h.y, 0, 0).expanded (6));
                text (g, "drag to set the tail", R (h.x - 80, h.y - 30, 160, 16), plex (12), col (Scr().text), Just::centred);
            }
            P2 tailHandle() const { return { screen.getX() + 40 + 1170 * (0.35f + 0.55f * set.big[im::bTail]), screen.getCentreY() }; }
            void paintCard (G& g, int q)
            {
                const auto r = card (q); const auto& s = set.part[(size_t) q]; const Col k = col (T().slot[kSlot[q]]);
                g.setColour (col (T().panel)); g.fillRoundedRectangle (r, 14); g.setColour (col (T().line)); g.drawRoundedRectangle (r.reduced (0.5f), 14, 1);
                { juce::Graphics::ScopedSaveState save (g); g.reduceClipRegion (r.withHeight (3).toNearestInt()); g.setColour (k); g.fillRoundedRectangle (r, 14); }
                text (g, im::kPartName[q], R (r.getX() + 16, 370, 190, 28), fell (24), col (T().text));
                text (g, im::kPartJob[q], R (r.getX() + 16, 398, 200, 18), plex (13), col (T().muted));
                const auto f = plex (13);
                key (g, muteKey (q, 0), "M", s.mute, &f); key (g, muteKey (q, 1), "S", s.solo, &f);
                const R pic (r.getX() + 14, 422, 276, 80); g.setColour (col (Scr().inset)); g.fillRoundedRectangle (pic, 10);
                if (toy[(size_t) q].isValid()) { g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality); g.drawImage (toy[(size_t) q], pic.withSizeKeepingCentre (96, 76), juce::RectanglePlacement::centred); }
                const auto sf = plex (14);
                key (g, sourceKey (q, -1), "<"); key (g, sourceKey (q, 0), Str::fromUTF8 (im::sources (q)[(size_t) s.source].name), false, &sf); key (g, sourceKey (q, 1), ">");
                knob (g, knobAt (q, 0), 17, s.knob, im::kKnobName[q], k, false); knob (g, knobAt (q, 1), 17, s.level, "Level", k, false);
                if (s.mute) { g.setColour (col (T().bg, 0.45f)); g.fillRoundedRectangle (R (r.getX() + 2, 418, r.getWidth() - 4, 188), 10); }
            }
            void drawToys (double time)
            {
                const float at = rig.position();
                for (int q = 0; q < im::kParts; ++q)
                {
                    constexpr int w = 120, hh = 96; buf.assign ((size_t) (w * hh), 0u);
                    toys::Live v; v.time = time; v.level = at >= 0 ? juce::jmax (0.0f, 1.0f - at * 3.0f) : 0.0f; v.hitAge = (float) juce::jmin (1.0e9, time - struck);
                    toys::draw (kToy[q], v, kEngineTint[kToy[q]], buf.data(), w, hh);
                    auto& img = toy[(size_t) q]; if (! img.isValid()) img = juce::Image (juce::Image::ARGB, w, hh, true, juce::SoftwareImageType());
                    juce::Image::BitmapData px (img, juce::Image::BitmapData::writeOnly);
                    for (int y = 0; y < hh; ++y) std::memcpy (px.getLinePointer (y), buf.data() + (size_t) y * w, (size_t) w * 4);
                }
            }

            // ---------- the clock
            void timerCallback() override
            {
                const double time = juce::Time::getMillisecondCounterHiRes() * 0.001; bool again = false;
                if (rig.version() != seen) { seen = rig.version(); shown = rig.hit(); again = true; }
                if (const auto s = rig.settings(); ! dragging() && ! same (s, set)) { set = s; again = true; }      // a project or a preset changed it
                if (hear && ! dragging() && rig.ready()) { hear = false; strike(); }
                const bool live = rig.position() >= 0;
                if (live || wasLive || first) { drawToys (time); again = true; }
                if (rig.ready() != wasReady) { wasReady = ! wasReady; again = true; }
                wasLive = live; first = false; if (again) repaint();
            }
            static bool same (const im::Settings& a, const im::Settings& b)
            {
                if (a.preset != b.preset || a.distance != b.distance || a.big != b.big) return false;
                for (int q = 0; q < im::kParts; ++q) { const auto &x = a.part[(size_t) q], &y = b.part[(size_t) q]; if (x.source != y.source || x.knob != y.knob || x.level != y.level || x.mute != y.mute || x.solo != y.solo) return false; }
                return true;
            }
            bool edited() const { im::Settings s; s.load (set.preset); return ! same (s, set); }
            void strike() { rig.play(); struck = juce::Time::getMillisecondCounterHiRes() * 0.001; }
            void apply (bool sound = true) { rig.set (set); if (sound) hear = true; repaint(); }

            // ---------- the mouse
            bool dragging() const { return held != nullptr || tailDrag || farDrag; }
            float* knobUnder (P2 at)
            {
                for (int k = 0; k < im::kBig; ++k) if (at.getDistanceFrom (bigAt (k)) < 46) return &set.big[(size_t) k];
                for (int q = 0; q < im::kParts; ++q) { if (at.getDistanceFrom (knobAt (q, 0)) < 24) return &set.part[(size_t) q].knob; if (at.getDistanceFrom (knobAt (q, 1)) < 24) return &set.part[(size_t) q].level; }
                return nullptr;
            }
            void mouseMove (const juce::MouseEvent& e) override { mouse = e.position; repaint(); }
            void mouseExit (const juce::MouseEvent&) override { mouse = { -1, -1 }; repaint(); }
            void mouseDown (const juce::MouseEvent& e) override
            {
                const P2 at = e.position; grabKeyboardFocus();
                if ((held = knobUnder (at)) != nullptr) { from = *held; return; }
                if (at.getDistanceFrom (tailHandle()) < 16) { tailDrag = true; return; }
                if (farTrack.expanded (8).contains (at)) { farDrag = true; setFar (at.x); return; }
                if (playKey.contains (at)) strike();
                else if (screen.contains (at)) strike();
            }
            void setFar (float x) { set.distance = std::pow (50.0f, juce::jlimit (0.0f, 1.0f, (x - farTrack.getX()) / farTrack.getWidth())); repaint(); rig.set (set); }
            void mouseDrag (const juce::MouseEvent& e) override
            {
                mouse = e.position;
                if (held != nullptr) { *held = juce::jlimit (0.0f, 1.0f, from - (float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.001f : 0.005f)); rig.set (set); repaint(); return; }
                if (tailDrag) { set.big[im::bTail] = juce::jlimit (0.0f, 1.0f, ((e.position.x - screen.getX() - 40) / 1170 - 0.35f) / 0.55f); rig.set (set); repaint(); return; }
                if (farDrag) { setFar (e.position.x); return; }
                if (dragKey.contains (e.mouseDownPosition) && e.getDistanceFromDragStart() > 6 && ! sending) dragOut();
            }
            void mouseUp (const juce::MouseEvent& e) override
            {
                if (dragging()) { const bool turned = e.getDistanceFromDragStart() > 0; held = nullptr; tailDrag = farDrag = false; if (turned || e.mouseDownPosition != e.position) hear = true; return; }
                sending = false;
                const P2 at = e.position; if (e.getDistanceFromDragStart() > 6) return;
                const int n = (int) im::presets().size();
                if (wsKey.contains (at)) { workshop(); return; }      // (this window goes away)
                if (gearKey.contains (at)) menu();
                if (prevKey.contains (at)) load ((set.preset + n - 1) % n);
                if (nextKey.contains (at)) load ((set.preset + 1) % n);
                if (nameKey.contains (at)) presetMenu();
                if (saveKey.contains (at)) save();
                if (diceKey.contains (at)) dice();
                if (takesKey.contains (at)) takes();
                if (exportKey.contains (at)) exportOne();
                if (dragKey.contains (at)) say ("Drag this key onto a track or a folder.");
                for (int k = 1; k < 6; ++k) if (R (232 + 112.0f * (float) k, 18, 108, 36).contains (at)) say (Str (kInstrument[k]) + " is not built yet: it is in the Workshop for now.");
                for (int q = 0; q < im::kParts; ++q)
                {
                    auto& s = set.part[(size_t) q]; const int m = (int) im::sources (q).size();
                    if (muteKey (q, 0).contains (at)) { s.mute = ! s.mute; apply(); }
                    if (muteKey (q, 1).contains (at)) { s.solo = ! s.solo; apply(); }
                    if (sourceKey (q, -1).contains (at)) { s.source = (s.source + m - 1) % m; apply(); }
                    if (sourceKey (q, 1).contains (at)) { s.source = (s.source + 1) % m; apply(); }
                    if (sourceKey (q, 0).contains (at)) sourceMenu (q);
                }
            }
            void mouseDoubleClick (const juce::MouseEvent& e) override
            {
                if (float* v = knobUnder (e.position)) { *v = 0.5f; apply(); }
                else if (farTrack.expanded (8).contains (e.position)) { set.distance = 1.0f; apply(); }
            }
            void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
            {
                if (float* v = knobUnder (e.position)) { *v = juce::jlimit (0.0f, 1.0f, *v + (w.deltaY > 0 ? 0.02f : w.deltaY < 0 ? -0.02f : 0.0f)); apply(); }
            }
            bool keyPressed (const juce::KeyPress& k) override
            {
                if (k.isKeyCode (juce::KeyPress::spaceKey)) { strike(); return true; }
                if (k.isKeyCode (juce::KeyPress::leftKey) || k.isKeyCode (juce::KeyPress::rightKey)) { const int n = (int) im::presets().size(); load ((set.preset + (k.isKeyCode (juce::KeyPress::leftKey) ? n - 1 : 1)) % n); return true; }
                return false;
            }

            // ---------- what the keys do
            void say (const Str& s) { note = s; repaint(); }
            void load (int i) { set.load (i); rig.setName ({}); note.clear(); apply(); }
            void open (juce::PopupMenu& m, R at, std::function<void (int)> take)
            {
                juce::Component::SafePointer<Front> safe (this);
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (at.toNearestInt())).withParentComponent (getParentComponent()), [safe, take] (int r) { if (safe != nullptr && r > 0) take (r); });
            }
            void sourceMenu (int q)
            {
                juce::PopupMenu m; const auto& list = im::sources (q);
                for (int i = 0; i < (int) list.size(); ++i) m.addItem (i + 1, Str::fromUTF8 (list[(size_t) i].name), true, i == set.part[(size_t) q].source);
                open (m, sourceKey (q, 0), [this, q] (int r) { set.part[(size_t) q].source = r - 1; apply(); });
            }
            void presetMenu()
            {
                juce::PopupMenu m; for (int i = 0; i < (int) im::presets().size(); ++i) m.addItem (i + 1, im::presets()[(size_t) i].name, true, i == set.preset && rig.name() == im::presets()[(size_t) i].name);
                auto files = im::folder ("Impact Presets").findChildFiles (juce::File::findFiles, false, "*.xml"); files.sort();
                if (! files.isEmpty()) m.addSectionHeader ("Yours");
                for (int i = 0; i < files.size(); ++i) m.addItem (1000 + i, files[i].getFileNameWithoutExtension());
                open (m, nameKey, [this, files] (int r)
                {
                    if (r < 1000) { load (r - 1); return; }
                    if (auto x = juce::parseXML (files[r - 1000])) { set = im::read (*x); rig.setName (files[r - 1000].getFileNameWithoutExtension()); apply(); }
                });
            }
            void save()
            {
                int i = 1; juce::File f; do f = im::folder ("Impact Presets").getChildFile (Str (im::presets()[(size_t) set.preset].name) + " " + Str (i++) + ".xml"); while (f.existsAsFile());
                chooser = std::make_unique<juce::FileChooser> ("Save this Impact sound", f, "*.xml"); f.getParentDirectory().createDirectory();
                juce::Component::SafePointer<Front> safe (this);
                chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [safe] (const juce::FileChooser& c)
                {
                    const auto to = c.getResult(); if (safe == nullptr || to == juce::File()) return;
                    juce::XmlElement e (im::kTag); im::write (safe->set, e);
                    if (e.writeTo (to.withFileExtension ("xml"))) { safe->rig.setName (to.getFileNameWithoutExtension()); safe->say ("Saved."); } else safe->say ("It could not be saved there.");
                });
            }
            void dice()      // another hit: new sources and new amounts, around a preset
            {
                auto& rnd = juce::Random::getSystemRandom(); set.load (rnd.nextInt ((int) im::presets().size())); rig.setName ({});
                for (int q = 0; q < im::kParts; ++q) { auto& s = set.part[(size_t) q]; s.source = rnd.nextInt ((int) im::sources (q).size()); s.knob = 0.3f + 0.4f * rnd.nextFloat(); }
                for (auto& b : set.big) b = 0.3f + 0.4f * rnd.nextFloat();
                apply();
            }
            Str fileName() const { return juce::File::createLegalFileName (rig.name()).replaceCharacter (' ', '_'); }
            void dragOut()
            {
                if (shown == nullptr || ! rig.ready()) return;
                const auto f = im::folder ("Impact").getChildFile (fileName() + ".wav").getNonexistentSibling();
                if (! im::writeWav (f, *shown)) { say ("The file could not be written."); return; }
                sending = true; juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
            }
            void exportOne()
            {
                if (shown == nullptr || ! rig.ready()) return;
                chooser = std::make_unique<juce::FileChooser> ("Export this hit", im::folder ("Impact").getChildFile (fileName() + ".wav"), "*.wav"); im::folder ("Impact").createDirectory();
                juce::Component::SafePointer<Front> safe (this); auto h = shown;
                chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [safe, h] (const juce::FileChooser& c)
                {
                    const auto to = c.getResult(); if (safe == nullptr || to == juce::File()) return;
                    safe->say (im::writeWav (to.withFileExtension ("wav"), *h) ? "Exported." : "The file could not be written.");
                });
            }
            void takes()      // eight that differ as eight strikes would
            {
                const auto dir = im::folder ("Impact").getChildFile (fileName() + " takes").getNonexistentSibling();
                say ("Writing 8 takes...");
                juce::Component::SafePointer<Front> safe (this); const auto s = set; const double sr = shown != nullptr ? shown->sr : 48000.0; const auto name = fileName();
                juce::Thread::launch ([safe, s, sr, dir, name]
                {
                    im::Maker maker; int done = 0;
                    for (int k = 0; k < 8; ++k) done += im::writeWav (dir.getChildFile (name + "_" + Str (k + 1).paddedLeft ('0', 2) + ".wav"), *maker.make (s, sr, k)) ? 1 : 0;
                    juce::MessageManager::callAsync ([safe, dir, done] { if (safe == nullptr) return; safe->say (Str (done) + " takes in " + dir.getFullPathName()); dir.revealToUser(); });
                });
            }
            void menu()
            {
                juce::PopupMenu m; m.addItem (1, "Dark", true, ! savedLight()); m.addItem (2, "Light", true, savedLight()); m.addSeparator(); m.addItem (3, "Open the Workshop");
                open (m, gearKey, [this] (int r) { if (r == 3) workshop(); else theme (r == 2); });
            }

            CabalProcessor& p; im::Rig& rig; std::function<void()> workshop; std::function<void (bool)> theme;
            im::Settings set; std::shared_ptr<const im::Hit> shown; int seen = -1; bool hear = false, wasReady = false, wasLive = false, first = true, tailDrag = false, farDrag = false, sending = false;
            float* held = nullptr; float from = 0; P2 mouse { -1, -1 }; Str note; double struck = -1.0e9;
            std::array<juce::Image, im::kParts> toy; std::vector<std::uint32_t> buf; std::unique_ptr<juce::FileChooser> chooser;
        };
    }

    std::unique_ptr<juce::Component> makeImpactView (CabalProcessor& p, std::function<void()> workshop, std::function<void (bool)> theme) { return std::make_unique<Front> (p, std::move (workshop), std::move (theme)); }
}
