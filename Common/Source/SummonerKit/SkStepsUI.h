#pragma once

// Opt-in: the step sequencer's strip for a Rite window (SkRite.h): a row of small stones, a tiny velocity slider under each, and a line
// of settings over them. The pattern and its clock are in SkSteps.h. Deadfall is the example to copy.
//
//   sk::steps::Strip strip { proc, engine.pattern() };      addAndMakeVisible (strip);      strip.setBounds (18, y, W - 36, sk::steps::Strip::kHeight);
//   strip.markName = "Open";   a second state for a step (Shift-click): it shows a small ring; Hit::mark says it to the engine
//   strip.noteName = [] (int n) { ... };     how the key is written. Tell it a key was picked with strip.chooseKey (note)
//
//   a tuned pattern (SkSteps.h) also gets the Scale and shows each step's note; the wheel over a step moves it along the scale.
//   strip.ownPattern = [this] { ... };   fills the pattern with the preset's own: it is in the Edit menu, and Play uses it when the pattern is empty
//
//   a pattern with voices (Pattern::voices, Testudo) shows the voice's number on a step and has a button for the voice the next step gets:
//   strip.voiceName = "Shield";   strip.pen = 2;   strip.onPen = [] (int voice) { ... };   the wheel over a step moves it to another voice.
//   strip.drawMark draws the second state in the plugin's own way. With Pattern::markAlone a Shift-click marks a step without switching it on.
//
// Click a step to switch it, drag to paint, right-drag to clear. Drag across the sliders to draw velocities; the wheel moves one; a
// double click puts it back. Everything the strip changes is saved with the project, not in presets.

#include "SkRite.h"
#include "SkSteps.h"

namespace sk { namespace steps
{
    class Strip : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        static constexpr int kHeight = 88;
        juce::String markName;
        std::function<juce::String (int)> noteName = [] (int n) { return juce::MidiMessage::getMidiNoteName (n, true, true, 3); };

        std::function<void()> ownPattern;
        juce::String voiceName = "Voice"; int pen = 0; std::function<void (int)> onPen; std::function<void (juce::Graphics&, juce::Rectangle<float>, bool on, float alpha)> drawMark;

        Strip (SkProcessorBase& p, Pattern& q) : proc (p), pat (q) { startTimerHz (30); }
        ~Strip() override { stopTimer(); }

        void chooseKey (int note) { if (pat.note.load() == note && pat.keyChosen.load()) return; pat.note.store (note); pat.keyChosen.store (true); changed(); }
        // the key of a preset: taken only while the player has not picked one
        void suggestKey (int note) { if (! pat.keyChosen.load() || pat.empty()) { pat.keyChosen.store (false); pat.note.store (note); repaint(); } }

        juce::String getTooltip() override
        {
            const auto p = getMouseXYRelative().toFloat();
            switch (cellAt (p))
            {
                case cPlay:  return "Plays the pattern by itself, at the project's tempo. While the project plays, the pattern follows it.";
                case cHost:  return "On: the pattern plays along when the project plays, and bar 1 is step 1. Off: only the Play button starts it.";
                case cRate:  return "How long a step is. Click for the next one, right-click for the list.";
                case cSwing: return "Drag up or down. Every second step comes later: 67 is a triplet feel, 100 half a step.";
                case cSteps: return "How many steps before the pattern starts again, 1 to 32. Drag up or down.";
                case cScale: if (pat.voices > 0) return voiceName + " " + juce::String (pen + 1) + " goes on the next step you switch on. Click for the next one. The wheel over a step moves it to another.";
                             return "The scale the steps climb. Click for the next one.";
                case cKey:   if (pat.tuned) return "The key: the note the bottom row plays. Drag to move the whole pattern up or down.";
                             return "The note the pattern plays: the last key you pressed in this window. Drag to change it.";
                case cEdit:  return "Clear, fill, shift and undo.";
                default:     return {};
            }
        }

        void paint (juce::Graphics& g) override
        {
            const auto& P = rite::pal(); const int n = shownSteps(), len = pat.length.load(), now = pat.now.load();
            // the settings line
            auto text = [&] (int c, const juce::String& name, const juce::String& value, bool lit)
            {
                const auto r = cell (c); const bool over = hover == c;
                g.setColour (over ? P.accent.withAlpha (0.12f) : P.panel.withAlpha (0.45f)); g.fillRoundedRectangle (r, 3.0f);
                g.setColour (lit || over ? P.accent.withAlpha (0.8f) : P.line); g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
                g.setFont (rite::cinzel (9.5f).withExtraKerningFactor (0.08f)); g.setColour (P.dim);
                if (value.isEmpty()) { g.setColour (lit ? P.ink : P.dim); g.drawText (name.toUpperCase(), r, juce::Justification::centred, false); return; }
                g.drawText (name.toUpperCase(), r.reduced (7.0f, 0.0f), juce::Justification::centredLeft, false);
                g.setColour (P.ink); g.setFont (rite::mono (9.5f)); g.drawText (value, r.reduced (7.0f, 0.0f), juce::Justification::centredRight, false);
            };
            {
                const auto r = cell (cPlay); const bool lit = now >= 0 || pat.play.load(), over = hover == cPlay; const auto c = r.getCentre();
                g.setColour (lit ? P.accent.withAlpha (0.28f) : over ? P.accent.withAlpha (0.12f) : P.panel.withAlpha (0.45f)); g.fillRoundedRectangle (r, 3.0f);
                g.setColour (lit || over ? P.accent : P.line); g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
                g.setColour (lit ? P.ink : P.accent2);
                if (pat.play.load()) g.fillRect (juce::Rectangle<float> (7.0f, 7.0f).withCentre (c));
                else { juce::Path t; t.addTriangle (c.x - 3.0f, c.y - 4.5f, c.x - 3.0f, c.y + 4.5f, c.x + 4.5f, c.y); g.fillPath (t); }
            }
            text (cHost, "With host", {}, pat.withHost.load()); text (cRate, "Step", rateName (pat.rate.load()), false); text (cSwing, "Swing", juce::String (pat.swing.load()), false);
            text (cSteps, "Steps", juce::String (len), false); if (pat.voices <= 0) text (cKey, "Key", noteName (pat.note.load()), false); text (cEdit, "Edit", {}, false); if (pat.voices > 0) text (cScale, voiceName, juce::String (pen + 1), false); else if (pat.tuned) text (cScale, scaleAt (pat.scale.load()).name, {}, false);

            // the steps, in fours that change colour, and the sliders under them
            for (int i = 0; i < n; ++i)
            {
                const auto r = stepBox (i), s = sliderBox (i); const bool in = i < len, on = pat.on[i].load() != 0, dark = (i / 4) % 2 != 0, playing = i == now; const float v = (float) pat.velocity[i].load() / 127.0f;
                const float a = in ? 1.0f : 0.28f; const auto stone = dark ? P.line.interpolatedWith (juce::Colour (0xff8a3a55), 0.35f) : P.line.brighter (0.12f);
                const auto body = on ? P.accent.interpolatedWith (P.bg, 0.45f * (1.0f - v)) : stone;
                if (playing && in) rite::glow (g, r.getCentre(), r.getWidth() * 0.95f, P.glow, on ? 0.55f : 0.25f);
                g.setGradientFill (juce::ColourGradient (body.brighter (on ? 0.25f : 0.1f).withMultipliedAlpha (a), r.getX(), r.getY(), body.darker (0.25f).withMultipliedAlpha (a), r.getX(), r.getBottom(), false)); g.fillRoundedRectangle (r, 2.5f);
                g.setColour ((playing ? P.accent2 : on ? P.accent2.withAlpha (0.55f) : hoverStep == i ? P.accent : P.bg.brighter (0.05f)).withMultipliedAlpha (a)); g.drawRoundedRectangle (r.reduced (0.5f), 2.5f, playing ? 1.5f : 1.0f);
                if (pat.voices > 0 && on) { g.setColour (P.bg.withAlpha (0.9f * a)); g.setFont (rite::cinzel (n > 16 ? 9.5f : 12.0f)); g.drawText (juce::String (pat.row[i].load() + 1), r, juce::Justification::centred, false); }
                else if (pat.tuned && on) { g.setColour (P.bg.withAlpha (0.85f * a)); g.setFont (rite::mono (n > 16 ? 6.5f : 8.5f)); g.drawText (noteName (pat.noteOf (i)), r.expanded (2.0f, 0.0f), juce::Justification::centred, false); }
                if (i % 4 == 0 && ! on) { g.setColour (P.dim.withAlpha (0.7f * a)); g.setFont (rite::mono (8.0f)); g.drawText (juce::String (i + 1), r, juce::Justification::centred, false); }
                if (pat.mark[i].load() && drawMark) drawMark (g, r, on, a);
                else if (pat.mark[i].load() && markName.isNotEmpty()) { const float d = juce::jmin (9.0f, r.getWidth() * 0.5f); g.setColour ((on ? P.ink : P.dim).withMultipliedAlpha (a)); g.drawEllipse (juce::Rectangle<float> (d, d).withCentre (r.getCentre()), 1.5f); }

                const auto track = s.withSizeKeepingCentre (juce::jlimit (4.0f, 8.0f, s.getWidth() * 0.32f), s.getHeight()); const float y = track.getBottom() - track.getHeight() * v;
                g.setColour (P.bg.brighter (0.08f).withMultipliedAlpha (a)); g.fillRoundedRectangle (track, 2.0f); g.setColour (P.line.withMultipliedAlpha (a)); g.drawRoundedRectangle (track.reduced (0.25f), 2.0f, 0.8f);
                g.setColour ((on ? P.accent : P.dim.withAlpha (0.45f)).withMultipliedAlpha (a)); g.fillRoundedRectangle (track.withTop (y).reduced (1.0f, 0.0f), 1.5f);
                g.setColour ((on ? P.accent2 : P.dim).withMultipliedAlpha (a)); g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (s.getWidth() - 2.0f, track.getWidth() + 5.0f), 2.5f).withCentre ({ track.getCentreX(), juce::jlimit (track.getY() + 1.25f, track.getBottom() - 1.25f, y) }), 1.2f);
            }
            if (sayStep >= 0)
            {
                const auto t = juce::String (juce::roundToInt ((float) pat.velocity[sayStep].load() / 1.27f)) + " %"; const auto s = sliderBox (sayStep);
                auto r = juce::Rectangle<float> (36.0f, 13.0f).withCentre ({ s.getCentreX(), s.getY() - 9.0f }).constrainedWithin (getLocalBounds().toFloat());
                g.setColour (P.bg.withAlpha (0.95f)); g.fillRoundedRectangle (r, 3.0f); g.setColour (P.accent); g.drawRoundedRectangle (r, 3.0f, 1.0f); g.setColour (P.ink); g.setFont (rite::mono (9.0f)); g.drawText (t, r, juce::Justification::centred, false);
            }
        }

        void mouseMove (const juce::MouseEvent& e) override
        {
            const int c = cellAt (e.position), s = c < 0 && e.position.y < kSlidersY ? stepAt (e.position.x) : -1;
            setMouseCursor (c == cSwing || c == cSteps || c == cKey || (c < 0 && e.position.y >= kSlidersY) ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::PointingHandCursor);
            if (c != hover || s != hoverStep) { hover = c; hoverStep = s; repaint(); }
        }
        void mouseExit (const juce::MouseEvent&) override { hover = hoverStep = -1; if (drag == dNone) sayStep = -1; repaint(); }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const int c = cellAt (e.position); drag = dNone; dirty = false; before = pat.save(); lastPos = e.position;
            if (c >= 0)
            {
                downValue = c == cSwing ? pat.swing.load() : c == cSteps ? pat.length.load() : pat.note.load(); dragCell = c;
                if (c == cSwing || c == cSteps || c == cKey) drag = dCell;
                else if (c == cPlay) { if (! pat.play.load() && pat.empty() && ownPattern) { ownPattern(); dirty = true; } pat.play.store (! pat.play.load()); }
                else if (c == cScale && pat.voices > 0) { pen = (pen + 1) % pat.voices; if (onPen) onPen (pen); }
                else if (c == cScale) { pat.scale.store ((pat.scale.load() + 1) % kScales); dirty = true; }
                else if (c == cHost) { pat.withHost.store (! pat.withHost.load()); dirty = true; }
                else if (c == cRate) { if (e.mods.isPopupMenu()) rateMenu(); else { pat.rate.store ((pat.rate.load() + 1) % kRates); dirty = true; } }
                else if (c == cEdit) editMenu();
                repaint(); return;
            }
            if (e.position.y >= kSlidersY) { drag = dSlider; sliderTo (e.position, e.position); return; }
            const int i = stepAt (e.position.x); if (i < 0 || i >= pat.length.load()) return;
            if (e.mods.isShiftDown() && markName.isNotEmpty()) { pat.mark[i].store (pat.mark[i].load() ? 0 : 1); if (pat.mark[i].load() && ! pat.markAlone) pat.on[i].store (1); dirty = true; repaint(); return; }
            drag = dPaint; painting = ! e.mods.isPopupMenu() && pat.on[i].load() == 0; setStep (i);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (drag == dCell)
            {
                const float d = (float) -e.getDistanceFromDragStartY() + 0.35f * (float) e.getDistanceFromDragStartX();
                auto set = [this] (std::atomic<int>& a, int v) { if (a.load() != v) { a.store (v); dirty = true; repaint(); } };
                if (dragCell == cSwing) set (pat.swing, juce::jlimit (0, 100, downValue + juce::roundToInt (d * 0.7f)));
                else if (dragCell == cSteps) set (pat.length, juce::jlimit (1, kMax, downValue + juce::roundToInt (d / 7.0f)));
                else if (dragCell == cKey) { set (pat.note, juce::jlimit (0, 127, downValue + juce::roundToInt (d / 7.0f))); if (dirty) pat.keyChosen.store (true); }
            }
            else if (drag == dPaint) { const int a = stepAt (lastPos.x), b = stepAt (e.position.x); if (a >= 0 && b >= 0) for (int i = juce::jmin (a, b); i <= juce::jmax (a, b); ++i) setStep (i); }
            else if (drag == dSlider) sliderTo (lastPos, e.position);
            lastPos = e.position;
        }
        void mouseUp (const juce::MouseEvent&) override { drag = dNone; sayStep = -1; if (dirty) { remember(); changed(); } repaint(); }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            const int c = cellAt (e.position), i = stepAt (e.position.x); before = pat.save();
            if (c == cSwing) pat.swing.store (0); else if (c == cSteps) pat.length.store (16);
            else if (c < 0 && e.position.y >= kSlidersY && i >= 0) pat.velocity[i].store (kDefaultVelocity); else return;
            dirty = true; repaint();
        }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            const float d = w.isReversed ? -w.deltaY : w.deltaY; const int c = cellAt (e.position), i = stepAt (e.position.x); if (std::abs (d) < 0.001f || drag != dNone) return;
            const int by = d > 0.0f ? 1 : -1; const auto was = pat.save();
            if (c < 0 && i >= 0 && pat.tuned && e.position.y < kSlidersY) { if (t0Wheel()) return; pat.row[i].store ((std::uint8_t) juce::jlimit (0, pat.rows() - 1, (int) pat.row[i].load() + by)); }
            else if (c < 0 && i >= 0) pat.velocity[i].store ((std::uint8_t) juce::jlimit (1, 127, (int) pat.velocity[i].load() + by * 5));
            else if (c == cSwing) pat.swing.store (juce::jlimit (0, 100, pat.swing.load() + by * 2));
            else return;
            const auto t = juce::Time::getMillisecondCounter(); if (t - lastWheel > 800) { before = was; remember(); } lastWheel = t; changed(); repaint();
        }

        void undo() { if (! history.empty()) { const bool wasPlaying = pat.play.load(); pat.load (history.back()); history.pop_back(); pat.play.store (wasPlaying); changed(); repaint(); } }

        // a pattern edited somewhere else in the window (Springald's target): one undo step from begin to end
        void beginEdit() { before = pat.save(); }
        void endEdit() { if (before != pat.save()) { remember(); changed(); } repaint(); }

        // where things are, for tests and tips
        juce::Rectangle<float> stepBox (int i) const { const auto c = column (i); return c.withTrimmedTop ((float) kStepsY).withHeight (22.0f).reduced (1.5f, 0.0f); }
        juce::Rectangle<float> sliderBox (int i) const { return column (i).withTrimmedTop ((float) kSlidersY + 2.0f).reduced (1.0f, 0.0f); }
        enum Cell { cPlay = 0, cHost, cRate, cSwing, cSteps, cKey, cEdit, cScale, kCells };
        juce::Rectangle<float> cell (int c) const
        {
            static const float plain[] = { 34, 82, 84, 84, 80, 84, 48 }, wide[] = { 30, 74, 72, 74, 68, 66, 42, 74 }; static const int order[] = { cPlay, cHost, cRate, cSwing, cSteps, cKey, cScale, cEdit };   // (a tuned pattern has one more)
            if ((! pat.tuned && c == cScale) || (pat.voices > 0 && c == cKey)) return {};
            static const float voiced[] = { 34, 82, 80, 84, 80, 0, 48, 92 };           // (voices have no key: the engine's own keys play them)
            const float* w = pat.voices > 0 ? voiced : pat.tuned ? wide : plain; const int n = pat.voices > 0 ? 7 : pat.tuned ? 8 : 7, m = pat.tuned ? 8 : 7; float sum = 0.0f, x = 0.0f; for (int i = 0; i < m; ++i) sum += w[i];
            const float k = ((float) getWidth() - 6.0f * (float) (n - 1)) / sum; for (int q : order) { if (q == c) break; if ((q != cScale || pat.tuned) && (q != cKey || pat.voices <= 0)) x += w[q] * k + 6.0f; }
            return { x, 0.0f, w[c] * k, 18.0f };
        }

    private:
        static constexpr int kStepsY = 25, kSlidersY = 49;
        enum Drag { dNone, dCell, dPaint, dSlider };
        int shownSteps() const { return pat.length.load() > 16 ? 32 : 16; }
        // (a little more room between the fours)
        juce::Rectangle<float> column (int i) const
        {
            const int n = shownSteps(); const float gap = 5.0f, w = ((float) getWidth() - gap * (float) (n / 4 - 1)) / (float) n;
            return { (float) i * w + gap * (float) (i / 4), 0.0f, w, (float) getHeight() };
        }
        int cellAt (juce::Point<float> p) const { if (p.y < 20.0f) for (int c = 0; c < kCells; ++c) if (cell (c).contains (p)) return c; return p.y < (float) kStepsY - 3.0f ? (int) kCells : -1; }
        int stepAt (float x) const { const int n = shownSteps(); for (int i = 0; i < n; ++i) if (x < column (i).getRight() + 2.5f) return i; return n - 1; }

        void setStep (int i) { if (i < pat.length.load() && (pat.on[i].load() != 0) != painting) { pat.on[i].store (painting ? 1 : 0); if (! painting && ! pat.markAlone) pat.mark[i].store (0); if (painting && pat.voices > 0) pat.row[i].store ((std::uint8_t) juce::jlimit (0, pat.voices - 1, pen)); dirty = true; repaint(); } }
        void sliderTo (juce::Point<float> a, juce::Point<float> b)
        {
            const int ia = stepAt (a.x), ib = stepAt (b.x), lo = juce::jmin (ia, ib), hi = juce::jmax (ia, ib);
            for (int i = lo; i <= hi; ++i)
            {
                const auto s = sliderBox (i); const float t = ia == ib ? 1.0f : (float) (i - ia) / (float) (ib - ia), y = a.y + (b.y - a.y) * t;
                const int v = juce::jlimit (1, 127, juce::roundToInt (127.0f * (s.getBottom() - y) / s.getHeight())); if (pat.velocity[i].load() != v) { pat.velocity[i].store ((std::uint8_t) v); dirty = true; }
            }
            sayStep = ib; repaint();
        }

        void rateMenu()
        {
            juce::PopupMenu m; for (int r = 0; r < kRates; ++r) m.addItem (r + 1, rateName (r), true, pat.rate.load() == r);
            show (m, cRate, [this] (int r) { before = pat.save(); pat.rate.store (r - 1); remember(); changed(); repaint(); });
        }
        void editMenu()
        {
            juce::PopupMenu m; m.addItem (1, "Undo", ! history.empty()); m.addSeparator();
            m.addItem (2, "Fill every 2 steps"); m.addItem (3, "Fill every 4 steps"); m.addItem (4, "Fill every 8 steps"); m.addSeparator();
            m.addItem (5, "Shift left"); m.addItem (6, "Shift right"); m.addItem (7, "Vary the velocities"); m.addItem (8, "Reset the velocities"); m.addSeparator(); if (ownPattern) m.addItem (10, "The preset's own pattern"); if (pat.tuned) m.addItem (11, pat.voices > 0 ? "Vary the " + voiceName.toLowerCase() + "s" : juce::String ("Vary the notes")); m.addItem (9, "Clear");
            show (m, cEdit, [this] (int r)
            {
                if (r == 1) { undo(); return; }
                before = pat.save(); const int n = juce::jlimit (1, kMax, pat.length.load());
                if (r >= 2 && r <= 4) for (int i = 0; i < n; i += 1 << (r - 1)) pat.on[i].store (1);
                if (r == 5 || r == 6)
                {
                    std::uint8_t a[kMax], v[kMax], k[kMax], w[kMax]; for (int i = 0; i < n; ++i) { a[i] = pat.on[i]; v[i] = pat.velocity[i]; k[i] = pat.mark[i]; w[i] = pat.row[i]; }
                    for (int i = 0; i < n; ++i) { const int q = (i + (r == 5 ? 1 : n - 1)) % n; pat.on[i].store (a[q]); pat.velocity[i].store (v[q]); pat.mark[i].store (k[q]); pat.row[i].store (w[q]); }
                }
                if (r == 7) for (int i = 0; i < n; ++i) pat.velocity[i].store ((std::uint8_t) juce::jlimit (1, 127, (int) pat.velocity[i].load() + juce::Random::getSystemRandom().nextInt (31) - 15));
                if (r == 8) for (int i = 0; i < n; ++i) pat.velocity[i].store (kDefaultVelocity);
                if (r == 9) pat.clear();
                if (r == 10 && ownPattern) ownPattern();
                if (r == 11) for (int i = 0; i < n; ++i) if (pat.on[i].load() && i > 0) pat.row[i].store ((std::uint8_t) juce::jlimit (0, pat.rows() - 1, (int) pat.row[i].load() + juce::Random::getSystemRandom().nextInt (5) - 2));
                remember(); changed(); repaint();
            });
        }
        void show (juce::PopupMenu& m, int c, std::function<void (int)> then)
        {
            m.setLookAndFeel (&getLookAndFeel());
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (cell (c).toNearestInt())),
                             [safe = juce::Component::SafePointer<Strip> (this), then] (int r) { if (r > 0 && safe != nullptr) then (r); });
        }
        bool t0Wheel() { const auto t = juce::Time::getMillisecondCounter(); if (t - lastRowWheel < 90) return true; lastRowWheel = t; return false; }   // (a touchpad sends many small turns)
        void remember() { if (before != pat.save()) { history.push_back (before); if (history.size() > 60) history.erase (history.begin()); } }
        void changed() { proc.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true)); }   // (the project now has something to save)

        void timerCallback() override
        {
            // (also what someone else changed: a project loaded, an undo in the host)
            juce::int64 h = pat.now.load() + 2; auto mix = [&h] (int v) { h = h * 1099511628211ll + v; };
            mix (pat.length); mix (pat.rate); mix (pat.swing); mix (pat.note); mix (pat.withHost); mix (pat.play); for (int i = 0; i < kMax; ++i) mix (pat.on[i] + 2 * pat.mark[i] + 4 * pat.velocity[i]); if (pat.tuned) { mix (pat.scale); for (int i = 0; i < kMax; ++i) mix (pat.row[i]); }
            if (h != seen) { seen = h; repaint(); }
        }

        SkProcessorBase& proc; Pattern& pat;
        Drag drag = dNone; int dragCell = -1, downValue = 0, hover = -1, hoverStep = -1, sayStep = -1; bool painting = true, dirty = false;
        juce::Point<float> lastPos; std::string before; std::vector<std::string> history; juce::int64 seen = 0; juce::uint32 lastWheel = 0, lastRowWheel = 0;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Strip)
    };
}}
