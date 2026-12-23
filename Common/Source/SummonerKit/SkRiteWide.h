#pragma once

// The wide Rite: the shared layout for a plugin that has outgrown the ring of dials (Loot 3.0.0, Crema 2.0.0). Opt-in; the other
// Rites are unchanged. JUCE. The window is 880 x 640 and reads the same in every plugin:
//   y  72-166   the choice that shapes everything, the full width (Loot: Kind and Rarity; Crema: the two splits)
//   left        the picture you play (Loot: the card, 250 wide; Crema: the machine, 288 wide)
//   right       plates with the controls, the dials of the whole plugin on the last plate (y 418-518)
//   y 528-564   the buttons and what you drag out
//   header      undo and redo left of the preset (ENTER KEY left of those); the gear holds only what is set once
// Use: Editor (p, wide::spec (title, about, mark)), place your parts in resized() after Editor::resized(), draw the plates in paint()
// after Editor::paint(). Parts here: plate(), Level (a slider), Segments (a choice in view), Arrow, ParamUndo.

#include "SkRite.h"

namespace sk::rite::wide
{
    constexpr int kW = 880, kH = 640;
    const juce::Rectangle<int> kKeyR { 416, 17, 108, 22 }, kUndoR { 540, 14, 28, 28 }, kRedoR { 572, 14, 28, 28 };

    template <class Mark>
    inline Spec spec (const char* title, const char* about, Mark mark)
    {
        Spec s;
        s.title = title; s.about = about; s.mark = mark;
        s.w = kW; s.h = kH;
        s.keyR = kKeyR;
        s.trackOnly = true;
        return s;
    }

    // one value, wrapped in a gesture (a click)
    inline void setOnce (sk::SkProcessorBase& p, int i, float v) { if (std::abs (p.getParam (i) - v) > 1.0e-6f) p.setParamFromUi (i, v); }

    // a control that does nothing now is dimmed, never hidden
    inline void setEnabledLook (juce::Component& c, bool on) { if (c.isEnabled() != on) { c.setEnabled (on); c.setAlpha (on ? 1.0f : 0.42f); } }

    // the drawer's card, for the plates of the main page
    inline void plate (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& name)
    {
        const auto& P = sk::rite::pal();
        const float k = 4.0f;
        juce::Path c;
        c.startNewSubPath (r.getX() + k, r.getY()); c.lineTo (r.getRight() - k, r.getY()); c.lineTo (r.getRight(), r.getY() + k); c.lineTo (r.getRight(), r.getBottom() - k);
        c.lineTo (r.getRight() - k, r.getBottom()); c.lineTo (r.getX() + k, r.getBottom()); c.lineTo (r.getX(), r.getBottom() - k); c.lineTo (r.getX(), r.getY() + k); c.closeSubPath();
        g.setGradientFill (juce::ColourGradient (P.panel.brighter (0.08f), 0.0f, r.getY(), P.panel.darker (0.15f), 0.0f, r.getBottom(), false));
        g.fillPath (c);
        g.setColour (P.line);
        g.strokePath (c, juce::PathStrokeType (1.0f));
        if (name.isEmpty()) return;
        juce::Path d;
        const float cx = r.getX() + 16.0f, cy = r.getY() + 13.0f;
        d.addQuadrilateral (cx, cy - 3.5f, cx + 3.5f, cy, cx, cy + 3.5f, cx - 3.5f, cy);
        g.setColour (P.accent);
        g.fillPath (d);
        g.setFont (sk::rite::cinzel (11.0f).withExtraKerningFactor (0.2f));
        g.drawText (name, r.withTrimmedLeft (28.0f).withHeight (26.0f), juce::Justification::centredLeft, false);
    }

    // A level: a thin track you click or drag, its value at the right. Only the track answers.
    class Level : public juce::Slider
    {
    public:
        Level (sk::SkProcessorBase& p, int param) : info (p.info (param))
        {
            setSliderStyle (juce::Slider::LinearHorizontal);
            setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            setTooltip (p.paramHelp (param));
            sk::help::setTipTitle (*this, juce::String (info.name));
            attachment = std::make_unique<juce::SliderParameterAttachment> (*p.state->getParameter (info.id), *this, nullptr);
            setDoubleClickReturnValue (true, info.def);
        }
        void paint (juce::Graphics& g) override
        {
            const auto& P = pal();
            const float x0 = 6.0f, x1 = right(), cy = (float) getHeight() * 0.5f;
            const bool hot = isMouseOverOrDragging();
            const float norm = juce::jlimit (0.0f, 1.0f, sk::motion::animate (*this, (float) valueToProportionOfLength (getValue()), 0.002f).v), hx = x0 + (x1 - x0) * norm;
            g.setColour (P.line); g.fillRect (x0, cy - 1.5f, x1 - x0, 3.0f);
            g.setColour (P.accent); g.fillRect (x0, cy - 1.5f, hx - x0, 3.0f);
            glow (g, { hx, cy }, 10.0f, P.glow, hot ? 0.6f : 0.3f);
            g.setColour (P.accent2); g.fillEllipse (hx - 4.5f, cy - 4.5f, 9.0f, 9.0f);
            g.setColour (hot ? P.ink : P.accent2);
            g.setFont (mono (10.5f, 0.0f));
            g.drawText (skc::formatValue (info, getValue()), juce::Rectangle<float> (x1 + 8.0f, 0.0f, (float) getWidth() - x1 - 8.0f, (float) getHeight()), juce::Justification::centredRight, false);
        }
        void mouseDown (const juce::MouseEvent& e) override { off = e.position.x > right() + 7.0f; if (! off) { juce::Slider::mouseDown (e); put (e); } }
        void mouseDrag (const juce::MouseEvent& e) override { if (! off) put (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (! off) juce::Slider::mouseUp (e); }
    private:
        float right() const { return (float) getWidth() - 50.0f; }
        void put (const juce::MouseEvent& e) { if (! e.mods.isPopupMenu()) setValue (proportionOfLengthToValue (juce::jlimit (0.0, 1.0, (double) (e.position.x - 6.0f) / (double) (right() - 6.0f))), juce::sendNotificationSync); }
        const sk::ParamInfo& info;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
        bool off = false;
    };

    // A choice with every option in view, one click each.
    class Segments : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Segments (sk::SkProcessorBase& p, int i) : proc (p), index (i), n (juce::jmax (1, p.info (i).numChoices)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); sk::help::setTipTitle (*this, juce::String (p.info (i).name)); setTooltip (p.paramHelp (i)); }
        void paint (juce::Graphics& g) override
        {
            const auto& P = pal();
            const int cur = juce::jlimit (0, n - 1, (int) std::lround (proc.getParam (index)));
            for (int i = 0; i < n; ++i)
            {
                const auto r = tile (i);
                const bool on = i == cur, over = i == hover;
                g.setColour (on ? P.accent.withAlpha (0.24f) : P.bg.withAlpha (0.8f)); g.fillRoundedRectangle (r, 3.0f);
                g.setColour (on || over ? P.accent : P.line); g.drawRoundedRectangle (r, 3.0f, on ? 1.6f : 1.0f);
                g.setColour (on || over ? P.ink : P.dim); g.setFont (cinzel (11.0f).withExtraKerningFactor (0.05f));
                g.drawFittedText (juce::String (proc.info (index).choices[i]).toUpperCase(), r.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.8f);
            }
        }
        void mouseMove (const juce::MouseEvent& e) override { setHover (at (e.position)); }
        void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
        void mouseDown (const juce::MouseEvent& e) override { const int i = at (e.position); if (i >= 0) { setOnce (proc, index, (float) i); repaint(); } }
    private:
        juce::Rectangle<float> tile (int i) const { const float w = ((float) getWidth() - 4.0f * (float) (n - 1)) / (float) n; return juce::Rectangle<float> ((float) i * (w + 4.0f), 0.0f, w, (float) getHeight()).reduced (1.0f); }
        int at (juce::Point<float> p) const { for (int i = 0; i < n; ++i) if (tile (i).contains (p)) return i; return -1; }
        void setHover (int h) { if (h != hover) { hover = h; repaint(); } }
        sk::SkProcessorBase& proc;
        int index, n, hover = -1;
    };

    class Arrow : public juce::Button
    {
    public:
        explicit Arrow (bool isRedo) : juce::Button (isRedo ? "Redo" : "Undo"), redo (isRedo) {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto& P = pal();
            const auto b = getLocalBounds().toFloat().reduced (1.5f);
            g.setColour (down ? P.accent.withAlpha (0.25f) : P.bg.withAlpha (0.9f)); g.fillEllipse (b);
            g.setColour (over && isEnabled() ? P.accent : P.line); g.drawEllipse (b, 1.2f);
            const auto c = b.getCentre(); const float d = redo ? -1.0f : 1.0f;
            auto at = [&] (float x, float y) { return juce::Point<float> (c.x + d * x * 0.72f, c.y + y * 0.72f); };
            juce::Path a, h;
            a.startNewSubPath (at (-4, -3.5f)); a.lineTo (at (1.5f, -3.5f)); a.quadraticTo (at (7, -3.5f), at (7, 1.5f)); a.quadraticTo (at (7, 6.5f), at (1.5f, 6.5f)); a.lineTo (at (-3, 6.5f));
            h.addTriangle (at (-8.5f, -3.5f), at (-3.5f, -8), at (-3.5f, 1));
            g.setColour (skc::parch() ? P.ink : P.accent2); g.strokePath (a, juce::PathStrokeType (1.5f)); g.fillPath (h);
        }
    private:
        bool redo;
    };

    // A mouse button is held: the flag can drop between two events of a drag, the mouse itself does not forget.
    inline bool mouseHeld() { return juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown() || juce::Desktop::getInstance().getMainMouseSource().isDragging(); }

    // Undo and redo of the settings (Loot has its own, which covers sounds too). The stacks live in the processor, so they survive
    // closing the window, and a session restore clears them. Call touched() on every mouseDown in the window, track() in tick().
    class ParamUndo
    {
    public:
        ParamUndo (sk::SkProcessorBase& p) : proc (p)
        {
            undo.setTooltip ("Undo (Ctrl/Cmd + Z)");
            redo.setTooltip ("Redo (Ctrl/Cmd + Shift + Z)");
            undo.onClick = [this] { step (true); };
            redo.onClick = [this] { step (false); };
        }
        void place (juce::Component& c) { c.addAndMakeVisible (undo); c.addAndMakeVisible (redo); undo.setBounds (kUndoR); redo.setBounds (kRedoR); }
        void touched() { touch = 15; }   // ticks (10 a second) in which a change counts as yours
        void track()
        {
            show();
            auto cur = snapshot();
            auto& snap = proc.undoSnap;
            if (snap.size() != cur.size()) snap = cur;
            if (mouseHeld()) return;   // mid-gesture
            if (juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0) { touched(); return; }
            if (cur != snap)
            {
                if (touch > 0)
                {
                    proc.undoStack.push_back (snap);
                    if (proc.undoStack.size() > 100) proc.undoStack.erase (proc.undoStack.begin());
                    proc.redoStack.clear();
                }
                snap = cur;   // (automation and host changes fold in silently)
            }
            if (touch > 0) --touch;
            show();
        }
        void step (bool back)
        {
            track();   // a change of the last tenth of a second is not lost
            auto& from = back ? proc.undoStack : proc.redoStack;
            auto& to = back ? proc.redoStack : proc.undoStack;
            if (from.empty()) return;
            const auto target = from.back();
            from.pop_back();
            to.push_back (snapshot());
            for (int i = 0; i < (int) target.size(); ++i)
                if (target[(size_t) i] != proc.getParam (i)) proc.setParamFromUi (i, target[(size_t) i]);
            proc.undoSnap = snapshot();
            touch = 0;
            show();
        }
        bool key (const juce::KeyPress& k)
        {
            const auto m = k.getModifiers();
            if (! m.isCommandDown()) return false;
            if (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z') { step (! m.isShiftDown()); return true; }
            if (k.getKeyCode() == 'Y' || k.getKeyCode() == 'y') { step (false); return true; }
            return false;
        }
    private:
        void show() { setEnabledLook (undo, ! proc.undoStack.empty()); setEnabledLook (redo, ! proc.redoStack.empty()); }
        std::vector<float> snapshot() const
        {
            std::vector<float> v ((size_t) proc.numParams() + 3);
            for (int i = 0; i < (int) v.size(); ++i) v[(size_t) i] = proc.getParam (i);
            return v;
        }
        sk::SkProcessorBase& proc;
        Arrow undo { false }, redo { true };
        int touch = 0;
    };
}
