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
// With several rows (Pattern::voices) the strip shows the chosen row; the others are small dots on the stones. strip.voiceNames gives the rows their names and
// strip.voiceMenu adds to the menu of the Row button. A right click on a step opens its menu: chance, repeats, slide, the mark, the note.
// A to D are four patterns: a click changes over at the next bar. MIDI is dragged out into the project (strip.midiMark, strip.midiEdit).
//
// Click a step to switch it, drag to paint, right-drag to clear. Drag across the sliders to draw velocities; the wheel moves one; a
// double click puts it back. Everything the strip changes is saved with the project, and the user's own presets keep the patterns (Traits presetPattern, SkProcessor.h).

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
        juce::StringArray patternNames; std::function<void (int)> patternOf;   // the Edit menu's "Pattern of a preset": the steps only, the sound stays
        juce::String voiceName = "Voice"; int pen = 0; std::function<void (int)> onPen; std::function<void (juce::Graphics&, juce::Rectangle<float>, bool on, float alpha)> drawMark;
        std::function<juce::String (int)> voiceNames; std::function<void (juce::PopupMenu&)> voiceMenu; std::function<void (int)> onVoiceMenu;   // (ids from 100)
        std::function<juce::String (int)> strokeNames; int penStroke = 0;   // with pattern.strokes: what each stroke is called, and which one a new step gets
        std::function<void (bool menu, juce::Rectangle<int> onScreen)> dice;   // (opt-in: a die beside Edit; a right-click asks for its menu)
        std::function<void (int)> onSlot;                          // another way to change the pattern (all machines together)
        int midiMark = -1; std::function<void (Hit&)> midiEdit; std::function<double()> midiLead; std::function<void()> beforeMidi; juce::String midiTip;   // (midiLead: midiFile's lead; beforeMidi: before the file is written)

        Strip (SkProcessorBase& p, Pattern& q) : proc (p), pat (q) { startTimerHz (30); }
        ~Strip() override { stopTimer(); }

        void chooseKey (int note) { if (pat.note.load() == note && pat.keyChosen.load()) return; pat.note.store (note); pat.keyChosen.store (true); changed(); }
        void choose (int slot) { if (onSlot) onSlot (slot); else pat.want (slot); }      // pattern A to D
        int row() const { return pat.voices > 0 ? juce::jlimit (0, pat.lanes() - 1, pen) : 0; }
        int cellOf (int step) const { return Pattern::cell (row(), step); }
        // the key of a preset: taken only while the player has not picked one
        void suggestKey (int note) { if (! pat.keyChosen.load() || pat.empty()) { pat.keyChosen.store (false); pat.note.store (note); repaint(); } }

        juce::String getTooltip() override
        {
            const auto p = getMouseXYRelative().toFloat();
            switch (cellAt (p))
            {
                case cPlay:  return "Plays the pattern by itself, at the project's tempo. While the project plays, the pattern follows it.";
                case cHost:  return "On: the pattern plays along when the project plays, and bar 1 is step 1. Off: only the Play button starts it.";
                case cRate:  return "How long a step is.";
                case cSwing: return "Drag up or down. Every second step comes later: 67 is a triplet feel, 100 half a step.";
                case cSteps: return "How many steps before the pattern starts again, 1 to 32. Drag up or down.";
                case cScale: if (pat.voices > 0) return "The row these steps belong to. Every row has 32 steps of its own; the dots on a stone are the other rows.";
                             return "The scale the steps climb.";
                case cKey:   if (pat.tuned) return "The key: the note the bottom row plays. Drag to move the whole pattern up or down.";
                             return "The note the pattern plays: the last key you pressed in this window. Drag to change it.";
                case cDice:  return "Rolls this machine only. Right-click: what to roll, how far, and Undo.";
                case cEdit:  return "Clear, fill, shift, copy, undo, and what the sliders set.";
                case cSlot:  return "Four patterns. While it plays, another one comes in at the next bar.";
                case cMidi:  return "Drag this into your project: the pattern as a MIDI file." + (midiTip.isEmpty() ? juce::String() : " " + midiTip);
                case kCells: return p.y < (float) kSlidersY && p.y > (float) kStepsY ? juce::String ("Click a step to switch it. Right-click for its chance, repeats and more.") : juce::String();
                default:     return {};
            }
        }

        static juce::Colour stepInk (const rite::Palette& P, float alpha)   // what is written on a lit step
        {
           #ifdef SK_GRIMOIRE
            return P.ink.withAlpha (alpha);
           #else
            return P.bg.withAlpha (alpha);
           #endif
        }
        void paint (juce::Graphics& g) override
        {
           #ifdef SK_GRIMOIRE
            const auto& P = rite::screenPal();
           #else
            const auto& P = rite::pal();
           #endif
            const int n = shownSteps(), len = pat.length.load(), now = pat.now.load();
            // the settings line
           #ifdef SK_GRIMOIRE
            const auto& S = rite::screenPal();
           #endif
            auto text = [&] (int c, const juce::String& name, const juce::String& value, bool lit)
            {
                const auto r = cell (c); const bool over = hover == c;
               #ifdef SK_GRIMOIRE
                g.setColour (juce::Colour (sk::gm::screenTheme().card).withAlpha (over || lit ? 1.0f : 0.75f)); g.fillPath (sk::gm::cut (r, 4.0f));
                g.setColour (lit ? S.accent : sk::gm::col (sk::gm::screenTheme().gold, over ? 0.9f : 0.34f)); g.strokePath (sk::gm::cut (r.reduced (0.5f), 4.0f), juce::PathStrokeType (1.0f));
                if (value.isEmpty()) { g.setColour (lit ? S.ink : S.dim); g.setFont (sk::gm::book (11.5f)); g.drawFittedText (name, r.toNearestInt(), juce::Justification::centred, 1, 0.7f); return; }
                // a long value ("Open", "F#1") shrinks the word beside it, so the two never run into each other
                const auto inner = r.reduced (5.0f, 0.0f);
                const auto valueFont = sk::gm::book (12.0f);
                const float valueW = juce::GlyphArrangement::getStringWidth (valueFont, value) + 3.0f;
                g.setColour (sk::gm::col (sk::gm::screenTheme().gold)); g.setFont (sk::gm::book (9.0f).withExtraKerningFactor (0.06f));
                g.drawFittedText (name.toUpperCase(), inner.withTrimmedRight (valueW).toNearestInt(), juce::Justification::centredLeft, 1, 0.6f);
                g.setColour (S.ink); g.setFont (valueFont); g.drawText (value, inner, juce::Justification::centredRight, false);
                return;
               #endif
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
                g.setColour (lit ? P.ink : P.accent2);   // (play)
                if (pat.play.load()) g.fillRect (juce::Rectangle<float> (7.0f, 7.0f).withCentre (c));
                else { juce::Path t; t.addTriangle (c.x - 3.0f, c.y - 4.5f, c.x - 3.0f, c.y + 4.5f, c.x + 4.5f, c.y); g.fillPath (t); }
            }
            text (cHost, "Host", {}, pat.withHost.load()); text (cRate, "Step", rateName (pat.rate.load()), false); text (cSwing, "Swing", juce::String (pat.swing.load()), false);
            text (cSteps, "Steps", juce::String (len), false); if (hasKey()) text (cKey, "Key", noteName (pat.noteOf (cellOf (0)) - (pat.tuned && pat.voices <= 0 ? rowSemitones (pat.scale.load(), pat.row[0].load()) : 0)), false); text (cEdit, "Edit", {}, false);
            if (dice)
            {
                text (cDice, {}, {}, false); const auto d = juce::Rectangle<float> (11.0f, 11.0f).withCentre (cell (cDice).getCentre()); g.setColour (P.accent2); g.drawRoundedRectangle (d, 2.5f, 1.2f);
                for (int q = -1; q <= 1; ++q) g.fillEllipse (juce::Rectangle<float> (2.2f, 2.2f).withCentre (d.getCentre().translated (2.8f * (float) q, 2.8f * (float) q)));
            } text (cMidi, "MIDI", {}, false);
            for (int k = 0; k < kSlots; ++k)
            {
                const auto q = cell (cSlot); const auto r = q.withWidth (q.getWidth() / (float) kSlots).translated (q.getWidth() / (float) kSlots * (float) k, 0.0f).reduced (1.0f, 0.0f); const bool here = pat.slot.load() == k, waits = pat.next.load() == k && ! here;
                g.setColour (here ? P.accent.withAlpha (0.28f) : waits && blink ? P.accent.withAlpha (0.18f) : P.panel.withAlpha (0.45f)); g.fillRoundedRectangle (r, 3.0f); g.setColour (here || waits ? P.accent : hover == cSlot && hoverSlot == k ? P.accent.withAlpha (0.7f) : P.line); g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
                g.setColour (here ? P.ink : pat.slotEmpty (k) ? P.dim.withAlpha (0.55f) : P.accent2); g.setFont (rite::cinzel (10.0f)); g.drawText (juce::String::charToString ((juce::juce_wchar) ('A' + k)), r, juce::Justification::centred, false);
            } if (pat.voices > 0) text (cScale, voiceName, juce::String (row() + 1), false); else if (pat.tuned) text (cScale, scaleAt (pat.scale.load()).name, {}, false);

            // the steps, in fours that change colour, and the sliders under them
            for (int i = 0; i < n; ++i)
            {
                const auto r = stepBox (i), s = sliderBox (i); const int k = cellOf (i); const bool in = i < len, on = pat.on[k].load() != 0, dark = (i / 4) % 2 != 0, playing = i == now; const float v = (float) pat.velocity[k].load() / 127.0f;
                const int chance = pat.chance[k].load(), times = pat.repeats[k].load(); const float a = (in ? 1.0f : 0.28f) * (on ? 0.45f + 0.0055f * (float) chance : 1.0f); const auto stone = dark ? P.line.interpolatedWith (juce::Colour (0xff8a3a55), 0.35f) : P.line.brighter (0.12f);
               #ifdef SK_GRIMOIRE
                juce::ignoreUnused (stone, dark);
                const auto hue = i == 0 ? juce::Colour (sk::gm::screenTheme().ember) : P.accent;
                const float wide = juce::jmin (17.0f, r.getWidth() - 2.5f);
                const auto slot = juce::Rectangle<float> (r.getCentreX() - wide * 0.5f, r.getY(), wide, s.getBottom() - r.getY());
                {
                    const float set = sliders == 0 ? v : sliders == 1 ? (float) chance * 0.01f : (float) (times - 1) / (float) (kRepeats - 1);
                    const float y = juce::jlimit (s.getY() + 2.0f, s.getBottom() - 3.0f, s.getBottom() - s.getHeight() * set), rr = juce::jmin (5.0f, wide * 0.4f);
                    if (playing && in) rite::glow (g, slot.getCentre(), slot.getHeight() * 0.6f, P.glow, on ? 0.45f : 0.2f);
                    g.setColour (juce::Colour (sk::gm::screenTheme().card).withMultipliedAlpha (in ? 1.0f : 0.4f)); g.fillRoundedRectangle (slot, rr);
                    if (on)
                    {
                        juce::Graphics::ScopedSaveState ss (g);
                        juce::Path clip; clip.addRoundedRectangle (slot, rr); g.reduceClipRegion (clip);
                        g.setColour (hue.withMultipliedAlpha (a)); g.fillRect (slot.withTop (y).reduced (juce::jmax (1.5f, wide * 0.14f), 0.0f));
                    }
                    g.setColour (playing ? P.ink : hoverStep == i ? P.accent : sk::gm::col (sk::gm::screenTheme().gold, (i % 4 == 0 ? 0.6f : 0.2f) * (in ? 1.0f : 0.4f)));
                    g.drawRoundedRectangle (slot.reduced (0.5f), rr, playing ? 1.4f : 0.9f);
                    if (on) sk::gm::diamond (g, { slot.getCentreX(), y }, juce::jmin (4.6f, wide * 0.42f), P.ink.withMultipliedAlpha (a));
                }
               #else
                const auto body = on ? P.accent.interpolatedWith (P.bg, 0.45f * (1.0f - v)) : stone;
                if (playing && in) rite::glow (g, r.getCentre(), r.getWidth() * 0.95f, P.glow, on ? 0.55f : 0.25f);
                g.setGradientFill (juce::ColourGradient (body.brighter (on ? 0.25f : 0.1f).withMultipliedAlpha (a), r.getX(), r.getY(), body.darker (0.25f).withMultipliedAlpha (a), r.getX(), r.getBottom(), false)); g.fillRoundedRectangle (r, 2.5f);
                g.setColour ((playing ? P.accent2 : on ? P.accent2.withAlpha (0.55f) : hoverStep == i ? P.accent : P.bg.brighter (0.05f)).withMultipliedAlpha (a)); g.drawRoundedRectangle (r.reduced (0.5f), 2.5f, playing ? 1.5f : 1.0f);
               #endif
                if (pat.slide[k].load() && on) { g.setColour (P.accent2.withMultipliedAlpha (a)); g.fillRoundedRectangle (juce::Rectangle<float> (r.getX() - r.getWidth() * 0.55f, r.getCentreY() - 1.5f, r.getWidth() * 0.75f, 3.0f), 1.5f); }
                if (pat.voices > 0)
                {
                    int q = 0; for (int l = 0; l < pat.lanes(); ++l) if (l != row()) { const float w = juce::jmin (3.4f, r.getWidth() / (float) pat.lanes()); if (pat.plays (Pattern::cell (l, i))) { g.setColour (P.accent2.withMultipliedAlpha (in ? (on ? 1.0f : 0.8f) : 0.25f)); g.fillEllipse (juce::Rectangle<float> (w, w).withCentre ({ r.getX() + r.getWidth() * ((float) q + 1.0f) / (float) pat.lanes(), r.getBottom() - 3.4f })); } ++q; }
                }
                if (pat.voices > 0 && pat.strokes > 0 && on && pat.row[k].load() > 0 && strokeNames) { g.setColour (stepInk (P, 0.9f * a)); g.setFont (rite::mono (n > 16 ? 8.0f : 10.0f)); g.drawText (strokeNames (pat.row[k].load()).substring (0, 1), r.translated (0.0f, -1.0f), juce::Justification::centred, false); }
                else if (pat.voices <= 0 && pat.tuned && on) { g.setColour (stepInk (P, 0.85f * a)); g.setFont (rite::mono (n > 16 ? 6.5f : 8.5f)); g.drawText (noteName (pat.noteOf (k)), r.expanded (2.0f, 0.0f), juce::Justification::centred, false); }
                if (i % 4 == 0 && ! on) { g.setColour (P.dim.withAlpha (0.7f * a)); g.setFont (rite::mono (8.0f)); g.drawText (juce::String (i + 1), r, juce::Justification::centred, false); }
                if (on && times > 1) { const float w = juce::jmin (3.0f, (r.getWidth() - 4.0f) / (float) times); for (int q = 0; q < times; ++q) { g.setColour (P.ink.withMultipliedAlpha (0.9f * a)); g.fillRect (juce::Rectangle<float> (w * 0.6f, 4.0f).withCentre ({ r.getCentreX() + w * ((float) q - 0.5f * (float) (times - 1)), r.getY() + 4.0f })); } }
                if (pat.mark[k].load() && drawMark) drawMark (g, r, on, a);
                else if (pat.mark[k].load() && markName.isNotEmpty()) { const float d = juce::jmin (9.0f, r.getWidth() * 0.5f); g.setColour ((on ? P.ink : P.dim).withMultipliedAlpha (a)); g.drawEllipse (juce::Rectangle<float> (d, d).withCentre (r.getCentre()), 1.5f); }

               #ifndef SK_GRIMOIRE
                const auto track = s.withSizeKeepingCentre (juce::jlimit (4.0f, 8.0f, s.getWidth() * 0.32f), s.getHeight()); const float set = sliders == 0 ? v : sliders == 1 ? (float) chance * 0.01f : (float) (times - 1) / (float) (kRepeats - 1), y = track.getBottom() - track.getHeight() * set; const auto fill = sliders == 0 ? P.accent : P.accent2;
                g.setColour (P.bg.brighter (0.08f).withMultipliedAlpha (a)); g.fillRoundedRectangle (track, 2.0f); g.setColour (P.line.withMultipliedAlpha (a)); g.drawRoundedRectangle (track.reduced (0.25f), 2.0f, 0.8f);
                g.setColour ((on ? fill : P.dim.withAlpha (0.45f)).withMultipliedAlpha (a)); g.fillRoundedRectangle (track.withTop (y).reduced (1.0f, 0.0f), 1.5f);
                g.setColour ((on ? P.accent2 : P.dim).withMultipliedAlpha (a)); g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (s.getWidth() - 2.0f, track.getWidth() + 5.0f), 2.5f).withCentre ({ track.getCentreX(), juce::jlimit (track.getY() + 1.25f, track.getBottom() - 1.25f, y) }), 1.2f);
               #endif
            }
            if (sayStep >= 0)
            {
                const int k = cellOf (sayStep); const auto t = sliders == 2 ? juce::String ((int) pat.repeats[k].load()) + " x" : juce::String (sliders == 1 ? (int) pat.chance[k].load() : juce::roundToInt ((float) pat.velocity[k].load() / 1.27f)) + " %"; const auto s = sliderBox (sayStep);
                auto r = juce::Rectangle<float> (36.0f, 13.0f).withCentre ({ s.getCentreX(), s.getY() - 9.0f }).constrainedWithin (getLocalBounds().toFloat());
                g.setColour (P.bg.withAlpha (0.95f)); g.fillRoundedRectangle (r, 3.0f); g.setColour (P.accent); g.drawRoundedRectangle (r, 3.0f, 1.0f); g.setColour (P.ink); g.setFont (rite::mono (9.0f)); g.drawText (t, r, juce::Justification::centred, false);
            }
        }

        void mouseMove (const juce::MouseEvent& e) override
        {
            const int c = cellAt (e.position), s = c < 0 && e.position.y < kSlidersY ? stepAt (e.position.x) : -1;
            setMouseCursor (c == cSwing || c == cSteps || c == cKey || (c < 0 && e.position.y >= kSlidersY) ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::PointingHandCursor);
            const int sl = c == cSlot ? slotAt (e.position.x) : -1; if (c != hover || s != hoverStep || sl != hoverSlot) { hoverSlot = sl; hover = c; hoverStep = s; repaint(); }
        }
        void mouseExit (const juce::MouseEvent&) override { hover = hoverStep = hoverSlot = -1; if (drag == dNone) sayStep = -1; repaint(); }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const int c = cellAt (e.position); drag = dNone; dirty = false; before = pat.save(); lastPos = e.position;
            if (c >= 0)
            {
                downValue = c == cSwing ? pat.swing.load() : c == cSteps ? pat.length.load() : pat.voices > 0 ? pat.noteOf (cellOf (0)) : pat.note.load(); dragCell = c;
                if (c == cSwing || c == cSteps || c == cKey) drag = dCell;
                else if (c == cPlay) { if (! pat.play.load() && pat.empty() && ownPattern) { ownPattern(); dirty = true; } pat.play.store (! pat.play.load()); }
                else if (c == cScale && pat.voices > 0) rowMenu();
                else if (c == cScale) scaleMenu();
                else if (c == cSlot) { const int k = slotAt (e.position.x); choose (k); }
                else if (c == cMidi) drag = dMidi;
                else if (c == cHost) { pat.withHost.store (! pat.withHost.load()); dirty = true; }
                else if (c == cRate) rateMenu();
                else if (c == cEdit) editMenu();
                else if (c == cDice && dice) dice (e.mods.isPopupMenu(), localAreaToGlobal (cell (cDice).toNearestInt()));
                repaint(); return;
            }
            if (e.position.y >= kSlidersY) { drag = dSlider; sliderTo (e.position, e.position); return; }
            const int i = stepAt (e.position.x); if (i < 0 || i >= pat.length.load()) return;
            const int k = cellOf (i);
            if (e.mods.isShiftDown() && markName.isNotEmpty()) { pat.mark[k].store (pat.mark[k].load() ? 0 : 1); if (pat.mark[k].load() && ! pat.markAlone) pat.on[k].store (1); dirty = true; repaint(); return; }
            if (e.mods.isPopupMenu()) { drag = dRight; downValue = i; return; }                       // (a drag clears, a click opens the step's menu)
            drag = dPaint; painting = pat.on[k].load() == 0; setStep (i);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (drag == dRight && e.mouseWasDraggedSinceMouseDown()) { drag = dPaint; painting = false; setStep (downValue); }
            if (drag == dMidi) { if (e.getDistanceFromDragStart() > 6) { drag = dNone; dragMidi(); } return; }
            if (drag == dCell)
            {
                const float d = (float) -e.getDistanceFromDragStartY() + 0.35f * (float) e.getDistanceFromDragStartX();
                auto set = [this] (std::atomic<int>& a, int v) { if (a.load() != v) { a.store (v); dirty = true; repaint(); } };
                if (dragCell == cSwing) set (pat.swing, juce::jlimit (0, 100, downValue + juce::roundToInt (d * 0.7f)));
                else if (dragCell == cSteps) set (pat.length, juce::jlimit (1, kMax, downValue + juce::roundToInt (d / 7.0f)));
                else if (dragCell == cKey && pat.laneKey[row()].load() >= 0) set (pat.laneKey[row()], juce::jlimit (0, 127, downValue + juce::roundToInt (d / 7.0f)));
                else if (dragCell == cKey) { set (pat.note, juce::jlimit (0, 127, downValue + juce::roundToInt (d / 7.0f))); if (dirty) pat.keyChosen.store (true); }
            }
            else if (drag == dPaint) { const int a = stepAt (lastPos.x), b = stepAt (e.position.x); if (a >= 0 && b >= 0) for (int i = juce::jmin (a, b); i <= juce::jmax (a, b); ++i) setStep (i); }
            else if (drag == dSlider) sliderTo (lastPos, e.position);
            lastPos = e.position;
        }
        void mouseUp (const juce::MouseEvent&) override { if (drag == dRight) { drag = dNone; stepMenu (downValue); return; } drag = dNone; sayStep = -1; if (dirty) { remember(); changed(); } repaint(); }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            const int c = cellAt (e.position), i = stepAt (e.position.x); before = pat.save();
            if (c == cSwing) pat.swing.store (0); else if (c == cSteps) pat.length.store (16);
            else if (c < 0 && e.position.y >= kSlidersY && i >= 0) put (cellOf (i), sliders == 0 ? kDefaultVelocity : sliders == 1 ? 100 : 1); else return;
            dirty = true; repaint();
        }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            const float d = w.isReversed ? -w.deltaY : w.deltaY; const int c = cellAt (e.position), i = stepAt (e.position.x); if (std::abs (d) < 0.001f || drag != dNone) return;
            const int by = d > 0.0f ? 1 : -1; const auto was = pat.save();
            if (c < 0 && i >= 0 && pat.tuned && pat.voices <= 0 && e.position.y < kSlidersY) { if (t0Wheel()) return; pat.row[i].store ((std::uint8_t) juce::jlimit (0, pat.rows() - 1, (int) pat.row[i].load() + by)); }
            else if (c < 0 && i >= 0) { if (sliders == 2 && t0Wheel()) return; put (cellOf (i), now (cellOf (i)) + by * (sliders == 2 ? 1 : 5)); }
            else if (c == cScale && pat.voices > 0) { if (t0Wheel()) return; const int q = juce::jlimit (0, pat.lanes() - 1, row() - by); if (q != row()) { pen = q; if (onPen) onPen (pen); repaint(); } return; }
            else if (c == cSwing) pat.swing.store (juce::jlimit (0, 100, pat.swing.load() + by * 2));
            else return;
            const auto t = juce::Time::getMillisecondCounter(); if (t - lastWheel > 800) { before = was; remember(); } lastWheel = t; changed(); repaint();
        }

        void undo() { if (pat.undo()) { changed(); repaint(); } }

        // a pattern edited somewhere else in the window (Springald's target): one undo step from begin to end
        void beginEdit() { before = pat.save(); }
        void endEdit() { if (before != pat.save()) { remember(); changed(); } repaint(); }

        // where things are, for tests and tips
        juce::Rectangle<float> stepBox (int i) const { const auto c = column (i); return c.withTrimmedTop ((float) kStepsY).withHeight (22.0f).reduced (1.5f, 0.0f); }
        juce::Rectangle<float> sliderBox (int i) const { return column (i).withTrimmedTop ((float) kSlidersY + 2.0f).reduced (1.0f, 0.0f); }
        enum Cell { cPlay = 0, cHost, cRate, cSwing, cSteps, cKey, cEdit, cScale, cSlot, cMidi, cDice, kCells };
        bool hasKey() const { return pat.voices <= 0 || ! pat.tuned; }
        juce::Rectangle<float> cell (int c) const
        {
            static constexpr int order[] = { cPlay, cHost, cSlot, cRate, cSwing, cSteps, cKey, cScale, cMidi, cEdit, cDice }; static constexpr float wide[] = { 26, 40, 70, 66, 70, 70, 66, 62, 41, 41, 24 }; constexpr float gap = 5.0f;
            float sum = 0.0f, x = 0.0f; int n = 0; auto has = [this] (int q) { return q == cDice ? dice != nullptr : q == cKey ? hasKey() : q == cScale ? pat.tuned || pat.voices > 0 : true; };
            for (int i = 0; i < 11; ++i) if (has (order[i])) { sum += wide[i]; ++n; }
            const float k = ((float) getWidth() - gap * (float) (n - 1)) / sum;
            for (int i = 0; i < 11; ++i) if (has (order[i])) { if (order[i] == c) return { x, 0.0f, wide[i] * k, 18.0f }; x += wide[i] * k + gap; }
            return {};
        }

    private:
        static constexpr int kStepsY = 25, kSlidersY = 49;
        enum Drag { dNone, dCell, dPaint, dSlider, dRight, dMidi };
        int slotAt (float x) const { const auto q = cell (cSlot); return juce::jlimit (0, kSlots - 1, (int) ((x - q.getX()) / q.getWidth() * (float) kSlots)); }
        // what the sliders set: strength, chance or repeats
        int now (int k) const { return sliders == 0 ? pat.velocity[k].load() : sliders == 1 ? pat.chance[k].load() : pat.repeats[k].load(); }
        void put (int k, int v) { auto& a = sliders == 0 ? pat.velocity[k] : sliders == 1 ? pat.chance[k] : pat.repeats[k]; a.store ((std::uint8_t) juce::jlimit (sliders == 1 ? 0 : 1, sliders == 0 ? 127 : sliders == 1 ? 100 : kRepeats, v)); }
        int shownSteps() const { return pat.length.load() > 16 ? 32 : 16; }
        // (a little more room between the fours)
        juce::Rectangle<float> column (int i) const
        {
            const int n = shownSteps(); const float gap = 5.0f, w = ((float) getWidth() - gap * (float) (n / 4 - 1)) / (float) n;
            return { (float) i * w + gap * (float) (i / 4), 0.0f, w, (float) getHeight() };
        }
        int cellAt (juce::Point<float> p) const { if (p.y < 20.0f) for (int c = 0; c < kCells; ++c) if (cell (c).contains (p)) return c; return p.y < (float) kStepsY - 3.0f ? (int) kCells : -1; }
        int stepAt (float x) const { const int n = shownSteps(); for (int i = 0; i < n; ++i) if (x < column (i).getRight() + 2.5f) return i; return n - 1; }

        void setStep (int i)
        {
            if (i < 0 || i >= pat.length.load()) return;
            const int k = cellOf (i); if ((pat.on[k].load() != 0) == painting && (painting || pat.mark[k].load() == 0)) return;
            pat.on[k].store (painting ? 1 : 0); if (painting && pat.strokes > 0) pat.row[k].store ((std::uint8_t) juce::jlimit (0, pat.strokes - 1, penStroke)); if (! painting) { pat.mark[k].store (0); pat.slide[k].store (0); pat.repeats[k].store (1); pat.chance[k].store (100); }
            dirty = true; repaint();
        }
        void sliderTo (juce::Point<float> a, juce::Point<float> b)
        {
            const int ia = stepAt (a.x), ib = stepAt (b.x), lo = juce::jmin (ia, ib), hi = juce::jmax (ia, ib);
            for (int i = lo; i <= hi; ++i)
            {
                const auto s = sliderBox (i); const float t = ia == ib ? 1.0f : (float) (i - ia) / (float) (ib - ia), y = a.y + (b.y - a.y) * t;
                const float u = juce::jlimit (0.0f, 1.0f, (s.getBottom() - y) / s.getHeight()); const int k = cellOf (i), was = now (k); put (k, sliders == 0 ? juce::roundToInt (127.0f * u) : sliders == 1 ? juce::roundToInt (20.0f * u) * 5 : 1 + juce::roundToInt ((float) (kRepeats - 1) * u)); if (now (k) != was) dirty = true;
            }
            sayStep = ib; repaint();
        }

        void rateMenu()
        {
            juce::PopupMenu m; for (int r = 0; r < kRates; ++r) m.addItem (r + 1, rateName (r), true, pat.rate.load() == r);
            show (m, cRate, [this] (int r) { before = pat.save(); pat.rate.store (r - 1); remember(); changed(); repaint(); });
        }
        void scaleMenu()
        {
            juce::PopupMenu m; for (int r = 0; r < kScales; ++r) m.addItem (r + 1, scaleAt (r).name, true, pat.scale.load() == r);
            show (m, cScale, [this] (int r) { before = pat.save(); pat.scale.store (r - 1); remember(); changed(); repaint(); });
        }
        void rowMenu()
        {
            juce::PopupMenu m; for (int r = 0; r < pat.lanes(); ++r) m.addItem (r + 1, voiceName + " " + juce::String (r + 1) + (voiceNames ? ": " + voiceNames (r) : juce::String()), true, r == row());
            if (voiceMenu) { m.addSeparator(); voiceMenu (m); }
            if (pat.strokes > 0 && strokeNames) { m.addSectionHeader ("New steps are"); for (int q = 0; q < pat.strokes; ++q) m.addItem (50 + q, strokeNames (q), true, penStroke == q); }
            show (m, cScale, [this] (int r) { if (r >= 50 && r < 50 + pat.strokes) penStroke = r - 50; else if (r >= 100) { if (onVoiceMenu) onVoiceMenu (r); } else { pen = r - 1; if (onPen) onPen (pen); } repaint(); });
        }
        void stepMenu (int i)
        {
            const int k = cellOf (i); juce::PopupMenu m, ch, re, no; m.addSectionHeader ("Step " + juce::String (i + 1)); static constexpr int odds[] = { 100, 90, 75, 66, 50, 33, 25, 10 };
            for (int q = 0; q < 8; ++q) ch.addItem (100 + q, juce::String (odds[q]) + " %", true, pat.chance[k].load() == odds[q]);
            for (int q = 1; q <= kRepeats; ++q) re.addItem (200 + q, juce::String (q), true, pat.repeats[k].load() == q);
            m.addItem (1, "On", true, pat.on[k].load() != 0); m.addSubMenu ("Chance: " + juce::String ((int) pat.chance[k].load()) + " %", ch); m.addSubMenu ("Repeats: " + juce::String ((int) pat.repeats[k].load()), re);
            if (pat.tuned && pat.voices <= 0) { for (int q = kRows; --q >= 0;) no.addItem (300 + q, noteName (juce::jlimit (0, 127, pat.note.load() + rowSemitones (pat.scale.load(), q))), true, pat.row[k].load() == q); m.addSubMenu ("Note: " + noteName (pat.noteOf (k)), no); m.addItem (2, "Slide into it", true, pat.slide[k].load() != 0); }
            if (pat.strokes > 0 && strokeNames) { m.addSectionHeader ("Stroke"); for (int q = 0; q < pat.strokes; ++q) m.addItem (300 + q, strokeNames (q), true, pat.row[k].load() == q); m.addSeparator(); }
            if (markName.isNotEmpty()) m.addItem (3, markName, true, pat.mark[k].load() != 0);
            m.addSeparator(); m.addItem (4, "Clear the step");
            m.setLookAndFeel (&getLookAndFeel());
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (stepBox (i).toNearestInt())), [safe = juce::Component::SafePointer<Strip> (this), k] (int r)
            {
                if (r <= 0 || safe == nullptr) return;
                auto& p = safe->pat; safe->before = p.save(); static constexpr int o[] = { 100, 90, 75, 66, 50, 33, 25, 10 };
                if (r == 1) p.on[k].store (p.on[k].load() ? 0 : 1); else if (r == 4) p.clearCell (k);
                else { if (r != 3 || ! p.markAlone) p.on[k].store (1); if (r == 2) p.slide[k].store (p.slide[k].load() ? 0 : 1); else if (r == 3) p.mark[k].store (p.mark[k].load() ? 0 : 1); else if (r >= 300) p.row[k].store ((std::uint8_t) (r - 300)); else if (r >= 200) p.repeats[k].store ((std::uint8_t) (r - 200)); else p.chance[k].store ((std::uint8_t) o[r - 100]); }
                safe->remember(); safe->changed(); safe->repaint();
            });
        }
        void dragMidi()
        {
            const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Audio Summoner"); dir.createDirectory(); const auto f = dir.getChildFile (proc.getName() + " pattern " + juce::String::charToString ((juce::juce_wchar) ('A' + pat.slot.load())) + ".mid");
            if (beforeMidi) beforeMidi();
            const auto bytes = midiFile (pat, proc.hostBpm.load(), pat.voices > 0 && ! pat.tuned, midiMark, midiEdit, midiLead ? midiLead() : 0.0); if (f.replaceWithData (bytes.data(), bytes.size())) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
        }
        void editMenu()
        {
            juce::PopupMenu m, to, sl, of; m.addItem (1, "Undo", pat.canUndo()); m.addSeparator();
            m.addItem (2, "Fill every 2 steps"); m.addItem (3, "Fill every 4 steps"); m.addItem (4, "Fill every 8 steps"); m.addSeparator();
            m.addItem (5, "Shift left"); m.addItem (6, "Shift right"); m.addItem (7, "Vary the velocities"); m.addItem (8, "Reset the velocities"); if (pat.tuned && pat.voices <= 0) m.addItem (11, "Vary the notes");
            m.addItem (12, "Repeat the first 16 steps to 32", pat.length.load() <= 16); m.addSeparator();
            for (int q = 0; q < kSlots; ++q) to.addItem (20 + q, juce::String::charToString ((juce::juce_wchar) ('A' + q)) + (pat.slotEmpty (q) ? "" : " (replaces it)"), q != pat.slot.load());
            static const char* const what[3] = { "Strength", "Chance", "Repeats" }; for (int q = 0; q < 3; ++q) sl.addItem (30 + q, what[q], true, sliders == q);
            m.addSubMenu ("Copy this pattern to", to); m.addSubMenu ("The sliders set", sl); if (ownPattern) m.addItem (10, "The preset's own pattern");
            if (patternOf) { for (int i = 0; i < patternNames.size(); ++i) of.addItem (1000 + i, patternNames[i]); m.addSubMenu ("Pattern of a preset", of); }
            m.addSeparator();
            if (pat.voices > 0) m.addItem (13, "Clear this " + voiceName.toLowerCase()); m.addItem (9, "Clear the pattern");
            show (m, cEdit, [this] (int r)
            {
                if (r == 1) { undo(); return; }
                if (r >= 30 && r < 1000) { sliders = r - 30; repaint(); return; }
                before = pat.save(); const int n = juce::jlimit (1, kMax, pat.length.load()), b = cellOf (0);
                if (r >= 2 && r <= 4) for (int i = 0; i < n; i += 1 << (r - 1)) pat.on[b + i].store (1);
                if (r == 5 || r == 6)
                {
                    auto old = std::make_unique<Page>(); old->copy (pat);
                    for (int l = 0; l < pat.lanes(); ++l) for (int i = 0; i < n; ++i) pat.copyCell (Pattern::cell (l, i), *old, Pattern::cell (l, (i + (r == 5 ? 1 : n - 1)) % n));
                }
                if (r == 7) for (int i = 0; i < n; ++i) pat.velocity[b + i].store ((std::uint8_t) juce::jlimit (1, 127, (int) pat.velocity[b + i].load() + juce::Random::getSystemRandom().nextInt (31) - 15));
                if (r == 8) for (int i = 0; i < n; ++i) pat.velocity[b + i].store (kDefaultVelocity);
                if (r == 9) pat.clear();
                if (r == 10 && ownPattern) ownPattern();
                if (r >= 1000 && patternOf) patternOf (r - 1000);
                if (r == 11) for (int i = 1; i < n; ++i) if (pat.on[i].load()) pat.row[i].store ((std::uint8_t) juce::jlimit (0, pat.rows() - 1, (int) pat.row[i].load() + juce::Random::getSystemRandom().nextInt (5) - 2));
                if (r == 12) { for (int l = 0; l < pat.lanes(); ++l) for (int i = 16; i < kMax; ++i) pat.copyCell (Pattern::cell (l, i), pat, Pattern::cell (l, i % 16)); pat.length.store (kMax); }
                if (r == 13) for (int i = 0; i < kMax; ++i) pat.clearCell (b + i);
                if (r >= 20 && r < 20 + kSlots) pat.copyTo (r - 20);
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
        void remember() { if (before != pat.save()) pat.remember (before); }
        void changed() { proc.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true)); }   // (the project now has something to save)

        void timerCallback() override
        {
            // (also what someone else changed: a project loaded, an undo in the host)
            juce::int64 h = pat.now.load() + 2; auto mix = [&h] (int v) { h = h * 1099511628211ll + v; };
mix (pat.length); mix (pat.rate); mix (pat.swing); mix (pat.note); mix (pat.withHost); mix (pat.play); mix (pat.slot); mix (pat.next); mix (pat.scale); mix (pen);
            for (int i = 0; i < pat.lanes() * kMax; ++i) mix (pat.on[i] + 2 * pat.mark[i] + 4 * pat.velocity[i] + 1024 * pat.slide[i] + 2048 * pat.repeats[i] + 32768 * pat.chance[i] + 8388608 * pat.row[i]);
            for (int q = 0; q < kSlots; ++q) mix (pat.slotEmpty (q) ? 1 : 0); for (const auto& k : pat.laneKey) mix (k);
            // (a host that is not running its plugins: nobody else would change the pattern)
            if (pat.next.load() >= 0) { if (pat.now.load() < 0) { if (++waited > 12) pat.change (pat.next.load()); } else waited = 0; const bool b = (juce::Time::getMillisecondCounter() / 250) % 2 == 0; if (b != blink) { blink = b; repaint(); } } else waited = 0;
            if (h != seen) { seen = h; repaint(); }
        }

        SkProcessorBase& proc; Pattern& pat;
        Drag drag = dNone; int dragCell = -1, downValue = 0, hover = -1, hoverStep = -1, sayStep = -1, hoverSlot = -1, sliders = 0, waited = 0; bool painting = true, dirty = false, blink = false;
        juce::Point<float> lastPos; std::string before; juce::int64 seen = 0; juce::uint32 lastWheel = 0, lastRowWheel = 0;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Strip)
    };
}}
