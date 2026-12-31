#pragma once

// The wide Rite: the shared layout for a plugin that has outgrown the ring of dials (Loot 3.0.0, Crema 2.0.0). Opt-in; the other
// Rites are unchanged. JUCE. The window is 880 x 640 and reads the same in every plugin:
//   y  72-166   the choice that shapes everything, the full width (Loot: Kind and Rarity; Crema: the two splits)
//   left        the picture you play (Loot: the card, 250 wide; Crema: the machine, 288 wide)
//   right       plates with the controls, the dials of the whole plugin on the last plate (y 418-518)
//   y 528-564   the buttons and what you drag out
//   header      undo and redo left of the preset (ENTER KEY left of those); the gear holds only what is set once
// Use: Editor (p, wide::spec (title, about, mark)), place your parts in resized() after Editor::resized(), draw the plates in paint()
// after Editor::paint(). Parts here: plate(), Level (a slider), Segments (a choice in view), Arrow, ParamUndo; and Window, which does all of
// that for you (Farcall, Wayfarer, Bramble, Starchaser, Revenant): name the parts and their places, it lays them out and keeps Undo.

#include "SkRite.h"

namespace sk::rite::wide
{
    constexpr int kW = 880, kH = 640;
    const juce::Rectangle<int> kKeyR { 416, 17, 108, 22 }, kUndoR { 540, 14, 28, 28 }, kRedoR { 572, 14, 28, 28 };

   #ifdef SK_GRIMOIRE_R2
    inline constexpr float kNameFit = 0.62f;   // how far a row's name is squeezed before it is cut off
   #else
    inline constexpr float kNameFit = 0.8f;
   #endif

    template <class Mark>
    inline Spec spec (const char* title, const char* about, Mark mark, const char* sub = "")   // sub: the grimoire look's line under the name
    {
        Spec s;
        s.sub = sub;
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
       #ifdef SK_GRIMOIRE_R2
        const float k = 9.0f;
       #else
        const float k = 4.0f;
       #endif
        juce::Path c;
        c.startNewSubPath (r.getX() + k, r.getY()); c.lineTo (r.getRight() - k, r.getY()); c.lineTo (r.getRight(), r.getY() + k); c.lineTo (r.getRight(), r.getBottom() - k);
        c.lineTo (r.getRight() - k, r.getBottom()); c.lineTo (r.getX() + k, r.getBottom()); c.lineTo (r.getX(), r.getBottom() - k); c.lineTo (r.getX(), r.getY() + k); c.closeSubPath();
       #ifdef SK_GRIMOIRE_R2
        sk::gm::panel (g, r, k, P.panel, 0.55f, 0.18f);
       #else
        g.setGradientFill (juce::ColourGradient (P.panel.brighter (0.08f), 0.0f, r.getY(), P.panel.darker (0.15f), 0.0f, r.getBottom(), false));
        g.fillPath (c);
        g.setColour (P.line);
        g.strokePath (c, juce::PathStrokeType (1.0f));
       #endif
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
            {
                const juce::Rectangle<float> vr (x1 + 8.0f, 0.0f, (float) getWidth() - x1 - 8.0f, (float) getHeight());
                const auto vt = text ? text (getValue()) : skc::formatValue (info, getValue());
               #ifdef SK_GRIMOIRE
                g.drawFittedText (vt, vr.toNearestInt(), juce::Justification::centredRight, 1, 0.7f);   // squeezed rather than cut off
               #else
                g.drawText (vt, vr, juce::Justification::centredRight, false);
               #endif
            }
        }
        void mouseDown (const juce::MouseEvent& e) override { off = ! isEnabled() || e.position.x > right() + 7.0f; if (! off) { juce::Slider::mouseDown (e); put (e); } }
        void mouseDrag (const juce::MouseEvent& e) override { if (! off) put (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (! off) juce::Slider::mouseUp (e); }
        std::function<juce::String (double)> text;   // opt-in: the value without its unit (a column that names it)
        float valueW = 50.0f;                        // opt-in: a narrower value, when its text is shorter
    private:
        float right() const { return (float) getWidth() - valueW; }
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
               #ifdef SK_GRIMOIRE_R2
                const auto tileBox = sk::gm::cut (r.reduced (0.5f), 4.0f);
                g.setColour (on ? P.accent.withAlpha (0.24f) : (sk::gm::day() ? P.panel : P.bg.withAlpha (0.8f))); g.fillPath (tileBox);
                g.setColour (on || over ? P.accent : (sk::gm::day() ? sk::gm::gold (0.6f) : P.line)); g.strokePath (tileBox, juce::PathStrokeType (on ? 1.6f : 1.0f));
               #else
                g.setColour (on ? P.accent.withAlpha (0.24f) : P.bg.withAlpha (0.8f)); g.fillRoundedRectangle (r, 3.0f);
                g.setColour (on || over ? P.accent : P.line); g.drawRoundedRectangle (r, 3.0f, on ? 1.6f : 1.0f);
               #endif
                g.setColour (on || over ? P.ink : P.dim); g.setFont (cinzel (11.0f).withExtraKerningFactor (0.05f));
               #ifdef SK_GRIMOIRE_KEEP
                g.drawFittedText (word (i), r.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 0.65f);   // squeezed rather than cut off
               #else
                g.drawFittedText (word (i), r.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.8f);
               #endif
            }
        }
        void mouseMove (const juce::MouseEvent& e) override { setHover (at (e.position)); }
        void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
        void mouseDown (const juce::MouseEvent& e) override { const int i = isEnabled() ? at (e.position) : -1; if (i >= 0) { setOnce (proc, index, (float) i); repaint(); } }
        int columns = 0;              // opt-in: more than one row (0 = all in one)
        bool fitted = false;          // opt-in: each tile as wide as its word needs (one row)
        juce::StringArray names;      // opt-in: shorter words than the parameter's own
    private:
        juce::String word (int i) const { return names.size() == n ? names[i] : juce::String (proc.info (index).choices[i]).toUpperCase(); }
        juce::Rectangle<float> tile (int i) const
        {
            if (fitted && columns == 0)
            {
                const auto f = cinzel (11.0f).withExtraKerningFactor (0.05f);
                float sum = 0.0f, before = 0.0f, mine = 0.0f;
                for (int k = 0; k < n; ++k) { const float t = f.getStringWidthFloat (word (k)); sum += t; if (k < i) before += t; if (k == i) mine = t; }
                const float pad = ((float) getWidth() - 4.0f * (float) (n - 1) - sum) / (float) n;
                return juce::Rectangle<float> (before + (pad + 4.0f) * (float) i, 0.0f, mine + pad, (float) getHeight()).reduced (1.0f);
            }
            const int cols = columns > 0 ? columns : n, rows = (n + cols - 1) / cols;
            const float w = ((float) getWidth() - 4.0f * (float) (cols - 1)) / (float) cols, h = ((float) getHeight() - 2.0f * (float) (rows - 1)) / (float) rows;
            return juce::Rectangle<float> ((float) (i % cols) * (w + 4.0f), (float) (i / cols) * (h + 2.0f), w, h).reduced (1.0f);
        }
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

        // (opt-in) Undo and redo cover something that is not a setting too (Biome: its sounds). now() names the state it is in (a new
        // number after every change), put() brings a named state back. Set both, before the first tick.
        std::function<int()> extraNow;
        std::function<void (int)> extraPut;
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
            const int settings = (int) target.size() - (extraNow ? 1 : 0);
            for (int i = 0; i < settings; ++i)
                if (target[(size_t) i] != proc.getParam (i)) proc.setParamFromUi (i, target[(size_t) i]);
            if (extraPut && extraNow && ! target.empty()) extraPut ((int) target.back());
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
            if (extraNow) v.push_back ((float) extraNow());
            return v;
        }
        sk::SkProcessorBase& proc;
        Arrow undo { false }, redo { true };
        int touch = 0;
    };

    //==========================================================================
    // The parts below came with Farcall 3.6.0, Wayfarer 1.14.0, Bramble 1.11.0, Starchaser 1.7.0 and Revenant 2.6.0.

    // A level with its name before it.
    class Field : public juce::Component
    {
    public:
        Field (sk::SkProcessorBase& p, int param, juce::String label, int labelWidth) : level (p, param), name (std::move (label)), labelW (labelWidth)
        {
            addAndMakeVisible (level);
            setInterceptsMouseClicks (false, true);
        }
        void resized() override { level.setBounds (labelW, 0, getWidth() - labelW, getHeight()); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (pal().ink.withAlpha (0.85f)); g.setFont (cinzel (10.5f).withExtraKerningFactor (0.06f));
            g.drawFittedText (name.toUpperCase(), 0, 0, labelW - 2, getHeight(), juce::Justification::centredLeft, 1, kNameFit);
        }
        Level level;
    private:
        juce::String name;
        int labelW;
    };

    // A name before a choice, in the look of a Field's.
    class Label : public juce::Component
    {
    public:
        explicit Label (juce::String t) : text (std::move (t)) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (pal().ink.withAlpha (0.85f)); g.setFont (cinzel (10.5f).withExtraKerningFactor (0.06f));
            g.drawFittedText (text.toUpperCase(), getLocalBounds().withTrimmedRight (2), juce::Justification::centredLeft, 1, kNameFit);
        }
    private:
        juce::String text;
    };

    // A whole number you step with its arrows (shift: by 100) or type: a seed.
    class Number : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Number (sk::SkProcessorBase& p, int param, juce::String label, int labelWidth) : proc (p), index (param), name (std::move (label)), labelW (labelWidth)
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            sk::help::setTipTitle (*this, juce::String (p.info (param).name));
            setTooltip (juce::String (p.paramHelp (param)) + " Click the arrows to step (shift: by 100), the number to type one.");
        }
        void paint (juce::Graphics& g) override
        {
            const auto& P = pal();
            const float h = (float) getHeight(), cy = h * 0.5f, x0 = (float) labelW, x1 = (float) getWidth();
            g.setColour (P.ink.withAlpha (0.85f)); g.setFont (cinzel (10.5f).withExtraKerningFactor (0.06f));
            g.drawFittedText (name.toUpperCase(), 0, 0, labelW - 2, getHeight(), juce::Justification::centredLeft, 1, kNameFit);
            g.setColour (isMouseOver() ? P.accent : P.dim);
            juce::Path a;
            a.addTriangle (x0 + 6.0f, cy, x0 + 13.0f, cy - 5.0f, x0 + 13.0f, cy + 5.0f);
            a.addTriangle (x1 - 6.0f, cy, x1 - 13.0f, cy - 5.0f, x1 - 13.0f, cy + 5.0f);
            g.fillPath (a);
            g.setColour (isMouseOver() ? P.ink : P.accent2); g.setFont (mono (11.0f, 0.0f));
            g.drawText (juce::String (value()), juce::Rectangle<float> (x0 + 18.0f, 0.0f, x1 - x0 - 36.0f, h), juce::Justification::centred, false);
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.x < labelW || ! isEnabled()) return;
            const int step = e.mods.isShiftDown() ? 100 : 1;
            if (e.x < labelW + 24) { put (value() - step); return; }
            if (e.x > getWidth() - 24) { put (value() + step); return; }
            const auto& in = proc.info (index);
            auto* w = new juce::AlertWindow (in.name, "Type a number (" + juce::String ((int) in.lo) + " to " + juce::String ((int) in.hi) + ").", juce::MessageBoxIconType::NoIcon, this);
            w->addTextEditor ("n", juce::String (value()));
            w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<Number> (this), w] (int res)
            {
                if (safe == nullptr || res != 1) return;
                const auto t = w->getTextEditorContents ("n").trim();
                const auto& r = safe->proc.info (safe->index);
                if (t.isNotEmpty() && t.containsOnly ("0123456789") && t.getIntValue() >= (int) r.lo && t.getIntValue() <= (int) r.hi) safe->put (t.getIntValue());
            }), true);
        }
    private:
        int value() const { return (int) std::lround (proc.getParam (index)); }
        void put (int v)   // (past an end it comes round)
        {
            const int lo = (int) proc.info (index).lo, n = (int) proc.info (index).hi - lo + 1;
            setOnce (proc, index, (float) (((v - lo) % n + n) % n + lo));
            repaint();
        }
        sk::SkProcessorBase& proc;
        int index;
        juce::String name;
        int labelW;
    };

    // The name of a sound that is yours (filled mark) or built in (hollow mark).
    class SoundName : public juce::Component
    {
    public:
        SoundName() { setInterceptsMouseClicks (false, false); }
        void show (const juce::String& t, bool isOwn) { if (t != text || isOwn != own) { text = t; own = isOwn; repaint(); } }
        void paint (juce::Graphics& g) override
        {
            const auto& P = pal();
            const float cy = (float) getHeight() * 0.5f;
            juce::Path d; d.addQuadrilateral (6.0f, cy - 5.0f, 10.0f, cy, 6.0f, cy + 5.0f, 2.0f, cy);
            g.setColour (own ? P.accent : P.dim);
            if (own) g.fillPath (d); else g.strokePath (d, juce::PathStrokeType (1.2f));
            g.setFont (mono (10.5f, 0.0f));
            g.drawText (text, getLocalBounds().withTrimmedLeft (17), juce::Justification::centredLeft, true);
        }
    private:
        juce::String text;
        bool own = false;
    };

    // The window: undo and redo, and its parts at fixed places. In the constructor call at(), plateAt(), level(), choice(), dial(), key(),
    // flip(), number(), and finish() last. follow() runs ten times a second: dim what does nothing now, change a button's words.
    class Window : public sk::rite::Editor
    {
    public:
        Window (sk::SkProcessorBase& p, Spec s) : Editor (p, full (std::move (s))), undo (p) {}
        ~Window() override { removeMouseListener (this); }
        void paint (juce::Graphics& g) override { Editor::paint (g); for (auto& pl : plates) plate (g, pl.first.toFloat(), pl.second); }
        void resized() override { Editor::resized(); for (auto& a : placed) a.first->setBounds (a.second); }
        bool keyPressed (const juce::KeyPress& k) override { return undo.key (k); }
        void mouseDown (const juce::MouseEvent&) override { undo.touched(); }

    protected:
        using Area = juce::Rectangle<int>;
        virtual void follow() {}
        void touched() { undo.touched(); }   // a change of yours that is no mouse press (the wheel, a key), so Undo knows it
        // (opt-in) Undo covers this too: see ParamUndo::extraNow. Call before finish().
        void undoAlso (std::function<int()> now, std::function<void (int)> put) { undo.extraNow = std::move (now); undo.extraPut = std::move (put); }
        void finish()
        {
            undo.place (*this);
            addMouseListener (this, true);   // to know when you touched something (for Undo)
            setWantsKeyboardFocus (true);
            done = true;
            resized();
            tick();
        }
        void tick() override
        {
            if (! done) return;
            undo.track();
            for (auto& f : flips) f.first->setToggleState (on (f.second), juce::dontSendNotification);
            for (auto& w : watched) { const float v = proc.getParam (w.param); if (v != w.last) { w.last = v; w.c->repaint(); } }
            follow();
        }
        bool on (int param) const { return proc.getParam (param) > 0.5f; }
        int pick (int param) const { return (int) std::lround (proc.getParam (param)); }

        void at (juce::Component& c, Area r) { if (c.getParentComponent() == nullptr) addAndMakeVisible (c); placed.emplace_back (&c, r); c.setBounds (r); }
        void plateAt (Area r, const juce::String& name) { plates.emplace_back (r, name); }
        Field* level (int param, const juce::String& label, Area r, int labelW = 78) { auto* f = own (new Field (proc, param, label, labelW)); at (*f, r); return f; }
        Segments* choice (int param, Area r, bool fitted = true) { auto* c = own (new Segments (proc, param)); c->fitted = fitted; at (*c, r); watched.push_back ({ c, param, -1.0e9f }); return c; }
        Number* number (int param, const juce::String& label, Area r, int labelW = 78) { auto* c = own (new Number (proc, param, label, labelW)); at (*c, r); watched.push_back ({ c, param, -1.0e9f }); return c; }
        // the dial's ring stands 33 px under y; 84 high with its name
        Node* dial (int param, const juce::String& label, int centreX, int y, int w = 76) { auto* n = node (param, label, 0.0f); at (*n, { centreX - w / 2, y, w, 84 }); return n; }
        RiteButton* key (const juce::String& text, Area r, std::function<void()> fn, const juce::String& tip) { auto* b = button (text, std::move (fn)); b->setTooltip (tip); at (*b, r); return b; }
        // a button that stays down: an on / off setting
        RiteButton* flip (const juce::String& text, int param, Area r)
        {
            auto* b = key (text, r, [this, param] { proc.setParamFromUi (param, on (param) ? 0.0f : 1.0f); tick(); }, proc.paramHelp (param));
            flips.emplace_back (b, param);
            return b;
        }
        static void words (RiteButton* b, const juce::String& t) { if (b->getButtonText() != t) b->setButtonText (t); }

    private:
        static Spec full (Spec s) { s.panelBottom = 566; if (s.gearTip.isEmpty()) s.gearTip = "Light mode, and what you set once"; return s; }   // (the panels cover the plates and the buttons)
        template <class T> T* own (T* c) { parts.push_back (std::unique_ptr<juce::Component> (c)); return c; }
        struct Watch { juce::Component* c; int param; float last; };
        ParamUndo undo;
        std::vector<std::unique_ptr<juce::Component>> parts;
        std::vector<std::pair<juce::Component*, Area>> placed;
        std::vector<std::pair<Area, juce::String>> plates;
        std::vector<std::pair<RiteButton*, int>> flips;
        std::vector<Watch> watched;
        bool done = false;
    };
}
