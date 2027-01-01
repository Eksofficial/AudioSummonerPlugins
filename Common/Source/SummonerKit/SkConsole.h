#pragma once

// The console: the retro control-room window of Temper and Prism, as a kit base class for the plugins that follow them (Vane, Chantry 2, Chisel).
// Cream plastic and dark CRT screens with a DARK key that turns it into the family's slate (SkSlate.h: nails, runes, the haunting).
// A plugin derives from `Console`, adds panels and captions, makes keys, dials and screens, and overrides tick() and levels().
// Temper and Prism keep their own copies of these widgets for now.

#include "SkUI.h"
#include "SkPop.h"
#include "SkHelp.h"
#include "SkTipTitles.h"   // the tip card's heading from the parameter (SkHelp.h)
#include "SkSlate.h"
#include "SkPathStrip.h"
#include "SkPresetMenu.h"
#include "SkAB.h"
#include "SkSkinPref.h"
#include "SkRandom.h"
#include "SkGameBand.h"
#include "SkPlaceClip.h"
#include "SkLitChannel.h"
#include <functional>
#include <memory>
#include <vector>

namespace sk::con
{
    inline juce::Colour col (juce::uint32 v) { return juce::Colour (v); }

    // the skin: light (cream plastic) or dark (the slate); one window at a time uses it
    inline juce::Colour kBack = col (0xff25221f), kCream = col (0xffd8d2c4), kCreamHi = col (0xfff0ebe0), kCreamLo = col (0xffa8a192),
                        kWell = col (0xff9b988e), kInk = col (0xff4b473d), kInkDim = col (0xff6f6a5d), kRing = col (0xff141618), kTick = col (0xff62748a),
                        kScreen = col (0xff141a1f), kText = col (0xffe6eef5), kTextDim = col (0xff7f93a3);
    inline juce::Colour kLit = col (0xffb9d8ff), kArc = col (0xff5aa9ee);             // the plugin sets these in its own colour (a lit key; a dial's arc in LIGHT)
    inline const juce::Colour kRed = col (0xffff7a6a);
    inline bool dark = false;
    inline bool hw = false;                       // HARDWARE: a pale mixer with rubber knobs and black keys; drawn on top of the dark mode (so the haunting stays), opt-in per plugin (hwOffered)
    inline bool hwOffered = false;
    inline bool crt = false;                      // opt-in per plugin: heavy scanlines and animated CRT artifacts (roll bar, flicker, a glitch that tears a line, speckle) on the screens in the dark look
    inline juce::Colour screenLight = kScreen, textLight = kText, textDimLight = kTextDim;
    inline void setColours (juce::Colour lit, juce::Colour arc, juce::Colour screen, juce::Colour text, juce::Colour textDim)
    {
        kLit = lit; kArc = arc; screenLight = screen; textLight = text; textDimLight = textDim;
    }
    inline void applySkin (bool d)
    {
        dark = d;
        if (d)
        {
            kBack = sk::slate::bg; kCream = col (0xff34363a); kCreamHi = col (0xff4a4d53); kCreamLo = col (0xff202226); kWell = col (0xff2a2c30);
            kInk = sk::slate::ink; kInkDim = sk::slate::dim; kRing = col (0xff08090a); kTick = sk::slate::line;
            kScreen = sk::slate::screen; kText = sk::slate::ink; kTextDim = sk::slate::dim;
        }
        else
        {
            kBack = col (0xff25221f); kCream = col (0xffd8d2c4); kCreamHi = col (0xfff0ebe0); kCreamLo = col (0xffa8a192); kWell = col (0xff9b988e);
            kInk = col (0xff4b473d); kInkDim = col (0xff6f6a5d); kRing = col (0xff141618); kTick = col (0xff62748a);
            kScreen = screenLight; kText = textLight; kTextDim = textDimLight;
        }
        { auto& mc = sk::slate::menu(); mc.bg = kScreen; mc.text = kText; mc.dim = kTextDim; mc.edge = d ? sk::slate::line : kInk.withAlpha (0.6f); mc.lit = &kLit; }
    }
    // 0 light, 1 dark, 2 hardware
    inline void applyMode (int m)
    {
        applySkin (m >= 1);
        hw = m == 2;
        if (hw)
        {
            kBack = col (0xffc3ccd4); kCream = col (0xffe6eaee); kCreamHi = col (0xfff4f6f8); kCreamLo = col (0xffc9d0d7); kWell = col (0xff15171a);
            kInk = col (0xff39424a); kInkDim = col (0xff6b7580); kRing = col (0xff08090a); kTick = col (0xff7a848e);
            kScreen = col (0xff070908); kText = col (0xffd8e8dc); kTextDim = col (0xff7f9487); kLit = col (0xffffc46b);
        }
    }
    // ---- THE 3D LOOK (opt-in, a test, off by default; Prism's look from 2.25, in the kit from 2026-12-14). A window that calls
    // Console::enable3D() sits on plates rendered in Blender (tools/console3d: console_scene.py builds each page from the window's
    // SK_LAYOUT dump, make_plates.py turns the renders into the plugin's Assets/). The panels, bezels, knob caps, key caps and fader
    // slots are pictures; the live parts (arcs, pointers, values, labels, lit keys, the screens and their CRT) are drawn on top.
    // Nothing changes for a window that does not call enable3D(), nor in the HW look.
    inline bool threeD = true;                                                         // the console look: a window that calls enable3D() shows its plates (SK_3D=0 turns them off for tests)
    inline bool plated3D (const juce::Component& c);                                   // c's window shows its plates now (defined after Console)
    inline void drawLitPlate (juce::Graphics& g, const juce::Component& c, juce::Rectangle<float> clip, juce::Point<float> shift = {});   // the lit plate under clip (c's own coordinates)

    inline juce::Font mono (float h, bool bold = true)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, bold ? juce::Font::bold : juce::Font::plain));
    }

    //==========================================================================
    inline void hwPanel (juce::Graphics& g, juce::Rectangle<float> r, float rad)
    {
        for (int i = 3; i >= 1; --i) { g.setColour (juce::Colours::black.withAlpha (0.07f)); g.fillRoundedRectangle (r.expanded ((float) i * 1.2f).translated (0.0f, 3.0f), rad + (float) i); }
        g.setColour (kCreamLo.darker (0.3f)); g.fillRoundedRectangle (r, rad);
        juce::ColourGradient gr (kCreamHi, r.getX(), r.getY(), kCreamLo, r.getX(), r.getBottom(), false); gr.addColour (0.4, kCream);
        g.setGradientFill (gr); g.fillRoundedRectangle (r.reduced (1.0f), rad - 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.018f));
        for (float y = r.getY() + 3.0f; y < r.getBottom() - 3.0f; y += 3.0f) g.fillRect (r.getX() + 3.0f, y, r.getWidth() - 6.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.85f)); g.drawRoundedRectangle (r.reduced (1.5f), rad - 1.0f, 1.0f);
        for (auto p : { juce::Point<float> (r.getX() + 9, r.getY() + 9), { r.getRight() - 9, r.getY() + 9 }, { r.getX() + 9, r.getBottom() - 9 }, { r.getRight() - 9, r.getBottom() - 9 } })
        {
            g.setGradientFill (juce::ColourGradient (juce::Colours::white, p.x - 1.5f, p.y - 1.5f, col (0xff6c7278), p.x + 2.5f, p.y + 2.5f, true)); g.fillEllipse (p.x - 3.0f, p.y - 3.0f, 6.0f, 6.0f);
            g.setColour (col (0xff454b51)); g.drawLine (p.x - 2.0f, p.y + 1.2f, p.x + 2.0f, p.y - 1.2f, 1.0f);
        }
    }
    inline void hwDeck (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (juce::Colours::white.withAlpha (0.8f)); g.fillRoundedRectangle (r.translated (0.0f, 1.0f), 12.0f);
        g.setGradientFill (juce::ColourGradient (col (0xff101214), r.getX(), r.getY(), col (0xff1a1c1f), r.getX(), r.getBottom(), false)); g.fillRoundedRectangle (r, 12.0f);
        g.setColour (juce::Colours::black); g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, 1.0f);
    }
    inline void cream (juce::Graphics& g, juce::Rectangle<float> r, float rad = 10.0f)
    {
        if (hw) { hwPanel (g, r, rad + 4.0f); return; }
        if (dark) { sk::slate::panel (g, r, rad); return; }
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (0.0f, 3.0f), rad);
        g.setGradientFill (juce::ColourGradient (kCreamHi, r.getX(), r.getY(), kCreamLo, r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        g.setColour (kCream); g.fillRoundedRectangle (r.reduced (1.5f), rad - 1.0f);
        g.setColour (kCreamHi.withAlpha (0.8f)); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        for (auto p : { juce::Point<float> (r.getX() + 8, r.getY() + 8), { r.getRight() - 8, r.getY() + 8 }, { r.getX() + 8, r.getBottom() - 8 }, { r.getRight() - 8, r.getBottom() - 8 } })
        {
            g.setColour (kCreamLo); g.fillEllipse (p.x - 2.5f, p.y - 2.5f, 5.0f, 5.0f);
            g.setColour (kInkDim); g.drawLine (p.x - 1.5f, p.y + 1.0f, p.x + 1.5f, p.y - 1.0f, 0.8f);
        }
    }
    inline void well (juce::Graphics& g, juce::Rectangle<float> r)
    {
        if (hw) { hwDeck (g, r); return; }
        if (dark) { sk::slate::inset (g, r); return; }
        g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (r.translated (0.0f, 2.0f), 9.0f);
        g.setGradientFill (juce::ColourGradient (kWell.darker (0.25f), r.getX(), r.getY(), kWell.brighter (0.08f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (kWell.brighter (0.3f).withAlpha (0.6f)); g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.0f);
    }
    inline void caption (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Colour c, juce::Justification j = juce::Justification::centredLeft)
    {
        if (sk::slate::kBook)
        {
            const auto t2 = sk::slate::titled (t);
            g.setColour (dark ? c : c.darker (0.7f)); sk::slate::letter (g, dark ? sk::slate::corrupt (t2, r.getX() > 0 ? (int) r.getX() * 31 + (int) r.getY() : 0) : t2, r.expanded (0.0f, 2.0f), r.getHeight() < 12.5f ? 11.5f : 13.0f, j);
            return;
        }
        g.setColour (c); g.setFont (dark ? sk::slate::font (9.5f).withExtraKerningFactor (0.1f) : mono (9.5f)); g.drawText (dark ? sk::slate::corrupt (t.toUpperCase(), r.getX() > 0 ? (int) r.getX() * 31 + (int) r.getY() : 0) : t, r, j, false);
    }

    //==========================================================================
    // A lit keycap: off it is cream, on it glows.
    class Key : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        juce::String text;
        juce::String prefix;                                                           // opt-in: what the key's value is, drawn before it ("RHYTHM: " before "OFF")
        std::function<bool()> isOn;
        std::function<void()> onClick;
        juce::Colour litInk = col (0);                                                 // opt-in: the text of a lit key in the light skin (0: a darker lit colour); Chisel's is the panel's ink, easier to read
        juce::Colour lit = col (0);                                                    // 0: the plugin's colour (kLit)
        float font = 11.0f;
        bool screenStyle = false;                                                      // drawn as part of a CRT (the title screen's page key)
        bool plated = false;                                                           // the 3D look: its cap is on the plate
        std::function<bool()> enabledIf;                                               // opt-in: while it returns false the key is greyed out and does nothing
        bool active() const { return ! enabledIf || enabledIf(); }
        std::function<bool()> dimIf;                                                  // opt-in: greyed while it returns true but still works (it has no effect just now)
        bool looksOn() const { return active() && ! (dimIf && dimIf()); }

        explicit Key (juce::String t = {}) : text (std::move (t)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics& g) override
        {
            paintKey (g);
            if (! looksOn()) { g.setColour (kCream.withAlpha (0.62f)); g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 5.0f); }
        }
        void paintKey (juce::Graphics& g)
        {
            const auto b = getLocalBounds().toFloat().reduced (1.0f);
            const bool on = isOn && isOn();
            const juce::String words = prefix + text;
            const juce::Colour lc = lit.getARGB() == 0 ? kLit : lit;
            if (screenStyle) { sk::slate::screenKey (g, b, words, font, on, over, down, lc, kScreen); return; }
            if (hw)
            {
                const auto face = b.withTrimmedBottom (down ? 1.0f : 3.0f).withTrimmedTop (down ? 2.0f : 0.0f);
                g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (b.translated (0.0f, 1.5f), 7.0f);
                g.setColour (juce::Colours::white.withAlpha (0.5f)); g.fillRoundedRectangle (b.translated (0.0f, 2.0f), 7.0f);
                g.setGradientFill (juce::ColourGradient (over ? col (0xff353a41) : col (0xff2c2f35), face.getX(), face.getY(), col (0xff0f1012), face.getX(), face.getBottom(), false));
                g.fillRoundedRectangle (face, 7.0f);
                g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawLine (face.getX() + 5.0f, face.getY() + 1.0f, face.getRight() - 5.0f, face.getY() + 1.0f, 1.0f);
                g.setColour (on ? (lit.getARGB() == 0 ? col (0xffffc46b) : lit) : col (0xffcfd4da)); g.setFont (mono (font));
                g.drawText (words, face.reduced (2.0f, 0.0f), juce::Justification::centred, true);
                return;
            }
            if (plated && plated3D (*this))
            {   // the 3D look: the cap is on the plate (lit, the lit plate's); the label is drawn
                if (on) drawLitPlate (g, *this, getLocalBounds().toFloat());
                const auto cap = b.reduced (0.8f, 0.0f).withTrimmedTop (0.4f).withTrimmedBottom (1.8f);
                if (down || over) { g.setColour (down ? juce::Colours::black.withAlpha (0.16f) : juce::Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (cap, 4.5f); }
                g.setColour (on ? (dark ? sk::slate::bg : litInk.getARGB() != 0 ? litInk : lc.darker (0.9f)) : (dark ? sk::slate::ink : kInk));
                if (sk::slate::kBook) { if (! dark) g.setColour (on ? lc.darker (2.4f) : kInk.darker (0.7f)); sk::slate::letter (g, sk::slate::titled (words), cap.reduced (2.0f, 0.0f).translated (0.0f, down ? 1.0f : 0.0f), sk::slate::bookPx (font), juce::Justification::centred); return; }
                g.setFont (dark ? sk::slate::font (font * 0.95f).withExtraKerningFactor (0.06f) : mono (font));
                g.drawText (dark ? words.toUpperCase() : words, cap.reduced (2.0f, 0.0f).translated (0.0f, down ? 1.0f : 0.0f), juce::Justification::centred, true);
                return;
            }
            if (dark) { sk::slate::key (g, b, words, font, on, over, down, lit.getARGB() == 0 ? sk::slate::emberHi : lit); return; }
            g.setColour (kCreamLo.darker (0.35f)); g.fillRoundedRectangle (b, 5.0f);
            const auto face = b.withTrimmedBottom (down ? 1.0f : 4.0f).withTrimmedTop (down ? 3.0f : 0.0f);
            if (on) { g.setColour (lc.withAlpha (0.28f)); g.fillRoundedRectangle (b.expanded (1.0f), 6.0f); }
            const juce::Colour top = on ? lc.brighter (0.35f) : (over ? kCreamHi.brighter (0.1f) : kCreamHi), bot = on ? lc : kCream;
            g.setGradientFill (juce::ColourGradient (top, face.getX(), face.getY(), bot, face.getX(), face.getBottom(), false));
            g.fillRoundedRectangle (face, 4.5f);
            g.setColour (juce::Colours::black.withAlpha (0.18f)); g.drawRoundedRectangle (face, 4.5f, 1.0f);
            g.setColour (on ? (litInk.getARGB() != 0 ? litInk : lc.darker (0.9f)) : kInk);
            if (sk::slate::kBook) { g.setColour (on ? lc.darker (2.4f) : kInk.darker (0.7f)); sk::slate::letter (g, sk::slate::titled (words), face.reduced (2.0f, 0.0f), sk::slate::bookPx (font), juce::Justification::centred); return; }
            g.setFont (mono (font));
            g.drawText (words, face.reduced (2.0f, 0.0f), juce::Justification::centred, true);
        }
        // opt-in: a right-click locks the key from RND (choice keys), or runs onRightClick
        std::function<bool()> lockedFn; std::function<void()> onLock, onRightClick;
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu() && (onLock || onRightClick)) { if (onLock) onLock(); else onRightClick(); repaint(); return; }
            if (! active()) return; down = true; repaint();
        }
        void paintOverChildren (juce::Graphics& g) override { if (lockedFn && lockedFn()) sk::rnd::drawLock (g, getLocalBounds().toFloat(), kLit); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            const bool hit = down && contains (e.getPosition()) && active();
            down = false; repaint();
            if (hit && onClick) onClick();
        }
        void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
        void refresh() { const bool o = isOn && isOn(); const bool a = looksOn(); if (o != last || a != lastActive) { last = o; lastActive = a; repaint(); } }
    private:
        bool down = false, over = false, last = false, lastActive = true;
    };

    //==========================================================================
    // A grey knob on a printed scale, with its name and a small value window. Drag up and down; double-click resets; the wheel steps.
    class Dial : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        // opt-in: while altOn() is true the dial stands for another parameter (altIndex) under altLabel (Vane: Orbit Rate becomes One Turn when Sync is on)
        int altIndex = -1; juce::String altLabel; std::function<bool()> altOn;
        // opt-in: the dial stands for whatever parameter pick() returns (-1 = keep the last one), under pickLabel() (Chantry 2: the effect chosen on a card)
        std::function<int()> pick; std::function<juce::String()> pickLabel;
        std::function<bool()> enabledIf;                       // opt-in: while it returns false the dial is greyed out and takes no mouse (Fray: Mid / High Drive in 1 Band)
        bool active() const { return ! enabledIf || enabledIf(); }
        // opt-in: while greyOn() is true the dial is drawn dimmed (the setting is not used right now); it still takes the mouse (Vane: Fly Position while Auto is on)
        std::function<bool()> greyOn;
        // opt-in: drawn as a vertical fader (the lit channel, standing up) instead of a knob; the mouse works the same (Anvil: the band Drives)
        bool fader = false;
        bool plated = false;                                   // the 3D look: the collar and the cap are on the plate (never a fader)
        bool rnd = true;                                       // opt-out: RND leaves this dial alone (Thud: Wind-up, which delays the track)
        // opt-in: the knob stands at this (plain) value, e.g. what a "0: as the shared one" setting uses now; and other words in the value window (Chisel)
        std::function<float()> shownValue; std::function<juce::String()> valueText;
        Dial (sk::SkProcessorBase& p, int idx, juce::String lbl) : proc (p), index (idx), baseIndex (idx), label (lbl), baseLabel (lbl)
        {
            prm = proc.state->getParameter (proc.info (idx).id);
            setTooltip (proc.paramHelp (idx));
            sk::help::setTipTitle (*this, juce::String (proc.info (idx).name));   // the tip card's heading
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        }
        ~Dial() override { stopTimer(); }
        void follow()
        {
            const bool a = altIndex >= 0 && altOn && altOn();
            const int chosen = pick ? pick() : -1, want = pick ? (chosen >= 0 ? chosen : index) : (a ? altIndex : baseIndex);
            if (pick && pickLabel && label != pickLabel()) { label = pickLabel(); repaint(); }
            if (want == index) return;
            if (dragging && prm != nullptr) prm->endChangeGesture();
            dragging = false; index = want; if (! (pick && pickLabel)) label = a ? altLabel : baseLabel;
            prm = proc.state->getParameter (proc.info (index).id); setTooltip (proc.paramHelp (index));
            sk::help::setTipTitle (*this, juce::String (proc.info (index).name));   // the tip card's heading
            lastValue = -1.0e9f; repaint();
        }
        // opt-in: a right-click locks the dial from RND (a padlock shows it)
        std::function<bool()> lockedFn; std::function<void()> onLock;
        int currentIndex() const { return index; }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu() && onLock) { onLock(); repaint(); return; }
            follow(); if (prm == nullptr || ! active()) return; dragging = true; startNorm = norm(); prm->beginChangeGesture();
        }
        void paintOverChildren (juce::Graphics& g) override { if (lockedFn && lockedFn()) sk::rnd::drawLock (g, getLocalBounds().toFloat(), kLit); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! dragging) return;
            setNorm (startNorm - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 700.0f : 170.0f));
        }
        void mouseUp (const juce::MouseEvent&) override { if (dragging && prm != nullptr) prm->endChangeGesture(); dragging = false; }
        void mouseDoubleClick (const juce::MouseEvent&) override
        {
            if (prm == nullptr || ! active()) return;
            prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (proc.info (index).def)); prm->endChangeGesture();
        }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
        {
            if (prm == nullptr || ! active() || w.deltaY == 0.0f) return;   // (a sideways scroll is not a step down)
            prm->beginChangeGesture(); setNorm (norm() + (w.deltaY > 0 ? 0.03f : -0.03f)); prm->endChangeGesture();
        }
        void refresh()
        {
            follow();
            if (active() != lastActive) { lastActive = active(); repaint(); }
            if (greyOn) { const bool gr = greyOn(); if (gr != greyed) { greyed = gr; setAlpha (gr ? 0.4f : 1.0f); } }
            if (proc.linkOn()) { const float o = proc.linkOffset (index); if (std::abs (o - linkOff) > 0.002f || (o == 0.0f) != (linkOff == 0.0f)) { linkOff = o; repaint(); } }
            const float v = shownValue ? shownValue() : proc.getParam (index);
            if (v != lastValue) { lastValue = v; repaint(); atMax = dark && norm() >= 0.985f; if (atMax && ! isTimerRunning()) startTimer (40); }
        }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const float valueH = 14.0f, labelH = 11.0f;
            const float s = juce::jmin (b.getWidth(), b.getHeight() - valueH - labelH - 2.0f);
            const juce::Rectangle<float> kb = juce::Rectangle<float> (s, s).withCentre ({ b.getCentreX(), b.getY() + s * 0.5f });
            const float cx = kb.getCentreX(), cy = kb.getCentreY(), R = s * 0.5f;
            const float n = norm();
            auto dir = [] (float t) { const float a = juce::degreesToRadians (-135.0f + 270.0f * t); return juce::Point<float> (std::sin (a), -std::cos (a)); };
            if (fader)
            {
                // the lit channel, standing up, from the top of the box to the label
                const auto slot = juce::Rectangle<float> (b.getCentreX() - 4.0f, b.getY() + 10.0f, 8.0f, b.getHeight() - valueH - labelH - 34.0f);
                const juce::Colour fillC = hw ? col (0xfff4f6f8) : (dark ? sk::slate::ember : kArc);
                g.setColour (kTick);
                for (int i = 0; i <= 10; ++i)
                {
                    const float y = slot.getBottom() - slot.getHeight() * (float) i / 10.0f, w = i % 5 == 0 ? 9.0f : 5.0f;
                    g.drawLine (slot.getX() - 4.0f - w, y, slot.getX() - 4.0f, y, i % 5 == 0 ? 1.4f : 1.0f);
                    g.drawLine (slot.getRight() + 4.0f, y, slot.getRight() + 4.0f + w, y, i % 5 == 0 ? 1.4f : 1.0f);
                }
                const float y = slot.getBottom() - slot.getHeight() * n;
                sk::litch::drawUp (g, slot.withSizeKeepingCentre (4.0f, slot.getHeight()), n, fillC, dark || hw);
                if (linkOff != 0.0f) { g.setColour (sk::slate::emberHi.withAlpha (0.8f)); const float ly = slot.getBottom() - slot.getHeight() * juce::jlimit (0.0f, 1.0f, n + linkOff); g.drawLine (slot.getRight() + 2.0f, y, slot.getRight() + 2.0f, ly, 2.0f); }
                caption (g, label.toUpperCase(), { 0.0f, b.getBottom() - valueH - labelH - 2.0f, b.getWidth(), labelH }, kInk, juce::Justification::centred);
            }
            else if (hw)
            {
                const float rr = R - 5.0f;
                g.setColour (kTick);                                                                         // the tick ring
                for (int i = 0; i <= 10; ++i)
                {
                    const float a = juce::degreesToRadians (-135.0f + 27.0f * (float) i), s0 = std::sin (a), c0 = std::cos (a), r0 = rr * 1.02f, r1 = rr * (i % 5 == 0 ? 1.2f : 1.12f);
                    g.drawLine (cx + s0 * r0, cy - c0 * r0, cx + s0 * r1, cy - c0 * r1, i % 5 == 0 ? 1.4f : 1.0f);
                }
                g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillEllipse (cx - rr * 0.78f, cy - rr * 0.78f + 2.0f, rr * 1.56f, rr * 1.56f);
                g.setGradientFill (juce::ColourGradient (col (0xff3b3f46), cx - rr * 0.3f, cy - rr * 0.4f, col (0xff050506), cx + rr * 0.7f, cy + rr * 0.8f, true));
                g.fillEllipse (cx - rr * 0.78f, cy - rr * 0.78f, rr * 1.56f, rr * 1.56f);
                g.setColour (col (0xff34373d)); g.drawEllipse (cx - rr * 0.78f, cy - rr * 0.78f, rr * 1.56f, rr * 1.56f, 1.0f);
                g.setColour (col (0xff2a2d32));
                for (int i = 0; i < 18; ++i) { const float a = juce::MathConstants<float>::twoPi * (float) i / 18.0f; g.fillEllipse (cx + std::sin (a) * rr * 0.5f - 0.7f, cy - std::cos (a) * rr * 0.5f - 0.7f, 1.4f, 1.4f); }
                const float pa = juce::degreesToRadians (-135.0f + 270.0f * n), ps = std::sin (pa), pc = std::cos (pa);
                g.setColour (col (0xfff4f6f8)); g.drawLine (cx + ps * rr * 0.4f, cy - pc * rr * 0.4f, cx + ps * rr * 0.72f, cy - pc * rr * 0.72f, 2.8f);
            }
            else if (plated && plated3D (*this))
            {   // the 3D look: the collar, the channel and the cap are on the plate; the arc and the pointer (and the dark look's ticks and ember dot) are drawn
                if (dark)
                {
                    const float r = R - 9.0f, ir = r - 6.0f;
                    constexpr float a0 = juce::MathConstants<float>::pi * 1.2f, a1 = juce::MathConstants<float>::pi * 2.8f;
                    const float ang = a0 + juce::jlimit (0.0f, 1.0f, n) * (a1 - a0);
                    g.setColour (grimoire::col::fg.withAlpha (0.22f));
                    for (int i = 0; i < 24; ++i)
                    {
                        const float a = (float) i / 24.0f * juce::MathConstants<float>::twoPi, r0 = r + 3.0f, r1 = r + ((i % 2) ? 5.5f : 8.0f) * 0.7f;
                        g.drawLine (cx + r0 * std::sin (a), cy - r0 * std::cos (a), cx + r1 * std::sin (a), cy - r1 * std::cos (a), 1.0f);
                    }
                    if (n > 0.001f)
                    {
                        juce::Path v; v.addCentredArc (cx, cy, r, r, 0.0f, a0, ang, true);
                        g.setColour (sk::slate::ember.withAlpha (0.25f)); g.strokePath (v, juce::PathStrokeType (4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                        g.setColour (sk::slate::ember); g.strokePath (v, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                    }
                    g.setColour (grimoire::col::fg);
                    g.drawLine (cx + ir * 0.25f * std::sin (ang), cy - ir * 0.25f * std::cos (ang), cx + ir * 0.92f * std::sin (ang), cy - ir * 0.92f * std::cos (ang), 1.8f);
                    if (sk::slate::kBook) sk::slate::dialDiamond (g, { cx, cy }, r, ang, grimoire::col::fg);
                    else
                    {
                        g.setColour (sk::slate::ember);
                        g.fillEllipse (cx + (ir + 0.5f) * std::sin (ang) - 2.0f, cy - (ir + 0.5f) * std::cos (ang) - 2.0f, 4.0f, 4.0f);
                    }
                }
                else
                {
                    const float ringR = R * 0.80f, ringW = R * 0.17f, capR = R * 0.62f;
                    if (n > 0.002f)
                    {
                        juce::Path arc;
                        arc.addCentredArc (cx, cy, ringR, ringR, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (-135.0f + 270.0f * n), true);
                        g.setColour (kArc.withAlpha (0.25f)); g.strokePath (arc, juce::PathStrokeType (ringW * 1.05f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
                        g.setColour (kArc); g.strokePath (arc, juce::PathStrokeType (ringW * 0.7f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
                    }
                    const auto d = dir (n);
                    g.setColour (juce::Colours::white.withAlpha (0.45f));
                    g.drawLine (cx + d.x * capR * 0.52f, cy + d.y * capR * 0.52f + 0.8f, cx + d.x * capR * 0.86f, cy + d.y * capR * 0.86f + 0.8f, 3.0f);
                    g.setColour (col (0xff4a5668));
                    g.drawLine (cx + d.x * capR * 0.52f, cy + d.y * capR * 0.52f, cx + d.x * capR * 0.86f, cy + d.y * capR * 0.86f, 3.0f);
                    if (sk::slate::kBook) sk::slate::dialDiamond (g, { cx, cy }, ringR, juce::degreesToRadians (-135.0f + 270.0f * n), kCreamHi);
                }
            }
            else if (dark)
            {
                grimoire::sigilKnob (g, { cx, cy }, R - 9.0f, n, false, false, sk::slate::ember);          // Matterize's knob
                if (sk::slate::kBook) sk::slate::dialDiamond (g, { cx, cy }, R - 9.0f, juce::MathConstants<float>::pi * (1.2f + 1.6f * juce::jlimit (0.0f, 1.0f, n)), grimoire::col::fg);
            }
            else
            {
                const float ringR = R * 0.80f, ringW = R * 0.17f, capR = R * 0.62f;
                g.setColour (kTick);
                for (float t : { 0.0f, 0.5f, 1.0f })
                {
                    const auto d = dir (t);
                    g.drawLine (cx + d.x * R * 0.84f, cy + d.y * R * 0.84f, cx + d.x * R * 1.04f, cy + d.y * R * 1.04f, 2.2f);
                }
                g.setColour (kRing); g.drawEllipse (cx - ringR, cy - ringR, ringR * 2.0f, ringR * 2.0f, ringW);
                if (n > 0.002f)
                {
                    juce::Path arc;
                    arc.addCentredArc (cx, cy, ringR, ringR, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (-135.0f + 270.0f * n), true);
                    g.setColour (kArc); g.strokePath (arc, juce::PathStrokeType (ringW * 0.8f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
                }
                for (int i = 4; i >= 1; --i)
                {
                    const float e = (float) i * 1.6f;
                    g.setColour (juce::Colours::black.withAlpha (0.06f)); g.fillEllipse (cx - capR - e, cy - capR - e + 3.0f, (capR + e) * 2.0f, (capR + e) * 2.0f);
                }
                g.setGradientFill (juce::ColourGradient (col (0xfff6f9fd), cx - capR * 0.5f, cy - capR, col (0xffc3cfdf), cx + capR * 0.5f, cy + capR, false));
                g.fillEllipse (cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);
                g.setColour (juce::Colours::white.withAlpha (0.8f)); g.drawEllipse (cx - capR + 0.5f, cy - capR + 0.5f, capR * 2.0f - 1.0f, capR * 2.0f - 1.0f, 1.0f);
                const auto d = dir (n);
                g.setColour (col (0xff4a5668));
                g.drawLine (cx + d.x * capR * 0.52f, cy + d.y * capR * 0.52f, cx + d.x * capR * 0.86f, cy + d.y * capR * 0.86f, 3.0f);
                if (sk::slate::kBook) sk::slate::dialDiamond (g, { cx, cy }, ringR, juce::degreesToRadians (-135.0f + 270.0f * n), kCreamHi);
            }
            if (! fader && linkOff != 0.0f) sk::ui::drawLinkArc (g, cx, cy, R + 1.0f, n, linkOff);   // Summoner Link: how far Puppeteer moves it
            if (! fader) caption (g, label.toUpperCase(), { 0.0f, kb.getBottom() + 1.0f, b.getWidth(), labelH }, kInk, juce::Justification::centred);
            if (dark && ! fader)
            {
                // a small rune before the name, and runes rising off the dial when it is at its maximum
                const float lw = sk::slate::nameWidth (label);
                const float rx = b.getCentreX() - lw * 0.5f - 7.0f;
                if (rx > 3.0f) sk::slate::rune (g, { rx, kb.getBottom() + 1.0f + labelH * 0.5f }, (int) label.hashCode() & 0x7fffffff, 0.45f, sk::slate::ember.withAlpha (0.6f));
                const auto tip = juce::Point<float> (cx + std::sin (juce::degreesToRadians (135.0f)) * (R - 8.0f), cy - std::cos (juce::degreesToRadians (135.0f)) * (R - 8.0f));
                for (const auto& ru : runes)
                {
                    const float u = ru.t / ru.life;
                    sk::slate::rune (g, { tip.x + ru.dx * u * 9.0f, tip.y - u * 20.0f }, ru.glyph, 0.55f, sk::slate::emberHi.withAlpha (0.7f * std::sin (juce::MathConstants<float>::pi * u)));
                }
            }
            const float vw = juce::jmin (b.getWidth(), 66.0f);
            const juce::Rectangle<float> vr (b.getCentreX() - vw * 0.5f, b.getBottom() - valueH, vw, valueH);
            if (! dark) { g.setColour (kScreen); g.fillRoundedRectangle (vr, 3.0f); }
            g.setColour (hw ? kInkDim : kText); g.setFont (mono (9.5f));
            g.drawText (valueText ? valueText() : pick && ! active() ? juce::String ("-") : skc::formatValue (proc.info (index), proc.getParam (index)), vr, juce::Justification::centred, true);
            if (! active() && ! pick) { g.setColour (kCream.withAlpha (0.66f)); g.fillRect (b.expanded (0.0f)); }
        }
    private:
        void timerCallback() override
        {
            const float dt = 0.04f;
            for (auto& r : runes) r.t += dt;
            runes.erase (std::remove_if (runes.begin(), runes.end(), [] (const Rune& r) { return r.t >= r.life; }), runes.end());
            if (atMax && dark)
            {
                spawnIn -= dt;
                if (spawnIn <= 0.0f && runes.size() < 3)
                {
                    static juce::Random rnd;
                    runes.push_back ({ 0.0f, 1.4f + 0.8f * rnd.nextFloat(), rnd.nextFloat() * 2.0f - 0.6f, rnd.nextInt (12) });
                    spawnIn = 0.5f + 0.5f * rnd.nextFloat();
                }
            }
            if (runes.empty() && ! atMax) stopTimer();
            repaint();
        }
        float norm() const { return prm != nullptr ? prm->convertTo0to1 (shownValue ? shownValue() : proc.getParam (index)) : 0.0f; }
        void setNorm (float n) { if (prm != nullptr) prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, n)); }
        struct Rune { float t, life, dx; int glyph; };
        std::vector<Rune> runes;
        bool atMax = false, greyed = false;
        float spawnIn = 0.0f;
        sk::SkProcessorBase& proc;
        int index, baseIndex;
        juce::String label, baseLabel;
        juce::RangedAudioParameter* prm = nullptr;
        float lastValue = -1.0e9f, startNorm = 0.0f, linkOff = 0.0f;
        bool dragging = false, lastActive = true;
    };

    //==========================================================================
    // A dark screen that draws itself with a function.
    class Screen : public juce::Component
    {
    public:
        std::function<void (juce::Graphics&, juce::Rectangle<float>)> draw;
        bool plated = false;                                                           // the 3D look: its bezel is on the plate
        Screen() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const float rad = juce::jmin (11.0f, b.getHeight() * 0.35f);
            if (! (plated && plated3D (*this))) { g.setColour (hw ? col (0xff000000) : (dark ? sk::slate::line : col (0xff090c10))); g.fillRoundedRectangle (b, rad); }
            const auto in = b.reduced (1.5f);
            g.setColour (kScreen); g.fillRoundedRectangle (in, rad - 1.5f);
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip; clip.addRoundedRectangle (in, rad - 1.5f);
            g.reduceClipRegion (clip);
            if (crt && dark && ! hw) sk::slate::crtScreen (g, in, kScreen, this, [&] (juce::Graphics& gg) { if (draw) draw (gg, in); });
            else if (draw) draw (g, in);
            if (! dark || hw)
            {
                g.setColour (juce::Colours::black.withAlpha (0.16f));
                for (float y = in.getY() + 1.0f; y < in.getBottom(); y += 3.0f) g.fillRect (in.getX(), y, in.getWidth(), 1.0f);
                g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, in.getCentreX(), in.getCentreY(),
                                                         juce::Colours::black.withAlpha (0.45f), in.getX(), in.getY(), true));
                g.fillRect (in);
                g.setColour (juce::Colours::white.withAlpha (0.025f));
                g.fillRoundedRectangle (in.reduced (3.0f).withHeight (in.getHeight() * 0.35f), rad * 0.6f);
            }
        }
    };

    //==========================================================================
    // THE PATH PAD (opt-in; Prism's window from 2.23 for the kit consoles). A glass screen with cells down its sides and a pad in the middle,
    // a row of cards under it, long Mix and Output faders at the foot. The glass draws the cells (so the CRT, its glitches and the cracks run
    // over them); a GlassHit on top of each takes the mouse. Nothing here is used unless a window calls Console::glass() / footFaders().
    class GlassHit : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<void (const juce::MouseEvent&)> onDown, onDrag, onUp, onDouble;
        std::function<void (const juce::MouseEvent&, float)> onWheel;
        std::function<int()> param;                  // a cell that stands for a parameter: RND sees it, a right-click locks it
        sk::SkProcessorBase* proc = nullptr;
        bool hover = true, rnd = true;
        float startNorm = 0.0f; juce::RangedAudioParameter* gest = nullptr;
        GlassHit() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        int paramIndex() const { return param ? param() : -1; }
        void paint (juce::Graphics& g) override
        {
            if (hover && over) { g.setColour ((dark ? sk::slate::emberHi : kLit).withAlpha (0.08f)); g.fillRect (getLocalBounds().reduced (1)); }
            if (proc != nullptr && paramIndex() >= 0 && sk::rnd::isLocked (*proc, paramIndex())) sk::rnd::drawLock (g, getLocalBounds().toFloat().reduced (2.0f), kLit);
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) { if (proc != nullptr && paramIndex() >= 0) { sk::rnd::toggleLock (*proc, paramIndex()); repaint(); } return; }
            if (onDown) onDown (e);
        }
        void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && onDrag) onDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && onUp) onUp (e); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { if (onDouble) onDouble (e); }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (onWheel) onWheel (e, w.deltaY); }
        void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    private:
        bool over = false;
    };

    // a long fader on the strip at the foot (Mix, Output): drag or click along it; double-click resets; the wheel steps; a right-click locks it from RND
    // the dark look's runes rising off a path-pad control at its maximum (a glass cell's gauge, a long fader's thumb), like the dials' (1 path pad only):
    // drawn from the clock, so whatever repaints the control every frame animates them
    inline void maxRunes (juce::Graphics& g, juce::Point<float> from, int seed, float rise)
    {
        const double t = juce::Time::getMillisecondCounterHiRes() * 0.001;
        for (int k = 0; k < 3; ++k)
        {
            const double ph = t / 1.8 + (double) k / 3.0 + (double) (seed & 7) * 0.11;
            const float u = (float) (ph - std::floor (ph));
            const int cyc = (int) std::floor (ph), glyph = (cyc * 5 + k * 7 + seed) & 0x7fffffff;
            const float dx = (float) ((glyph % 5) - 2) * 0.5f;
            sk::slate::rune (g, { from.x + dx * u * 9.0f, from.y - u * rise }, glyph % 12, 0.55f, sk::slate::emberHi.withAlpha (0.7f * std::sin (juce::MathConstants<float>::pi * u)));
        }
    }

    class Fader : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        bool rnd = true, foot = false;               // foot: on the strip of every page (footFaders)
        bool plated = false;                         // the 3D look: the slot and the thumb are the plate's
        std::function<juce::String()> pillText;      // opt-in: other words in the value box (a total, say)
        std::function<float()> mark;                 // opt-in: a second place on the track (0 to 1; under 0 none)
        Fader (sk::SkProcessorBase& p, int idx, juce::String lbl) : proc (p), index (idx), label (std::move (lbl))
        {
            prm = proc.state->getParameter (proc.info (idx).id);
            setTooltip (proc.paramHelp (idx) + " Drag along it; double-click resets; right-click locks it from RND.");
            sk::help::setTipTitle (*this, juce::String (proc.info (idx).name));   // the tip card's heading
            setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        }
        int currentIndex() const { return index; }
        void refresh() { const float v = proc.getParam (index); if (v != last || atMax()) { last = v; repaint(); } }   // at its maximum in the dark look it repaints every frame for the runes
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const auto tr = track();
            const float n = prm != nullptr ? prm->convertTo0to1 (proc.getParam (index)) : 0.0f;
            const auto lit = dark ? sk::slate::emberHi : kArc;
            caption (g, label, { 0.0f, 0.0f, labelW, b.getHeight() }, kInk);
            const auto edge = sk::litch::draw (g, tr, n, lit, dark);
            const juce::Rectangle<float> pill (b.getRight() - pillW, b.getCentreY() - 9.0f, pillW - 2.0f, 18.0f);
            g.setColour (kScreen); g.fillRoundedRectangle (pill, 3.0f);
            g.setColour (kText); g.setFont (mono (9.5f));
            g.drawText (pillText ? pillText() : skc::formatValue (proc.info (index), proc.getParam (index)), pill, juce::Justification::centred, true);
            if (const float mk = mark ? mark() : -1.0f; mk >= 0.0f) { g.setColour (kText); g.fillRect (tr.getX() + tr.getWidth() * juce::jmin (1.0f, mk) - 1.0f, tr.getCentreY() - 7.0f, 2.0f, 14.0f); }
            if (sk::rnd::isLocked (proc, index)) sk::rnd::drawLock (g, pill, kLit);
            if (atMax()) maxRunes (g, { edge.x, edge.y - 7.0f }, index, b.getCentreY() - 9.0f);
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) { sk::rnd::toggleLock (proc, index); repaint(); return; }
            if (prm == nullptr) return;
            dragging = true; prm->beginChangeGesture(); setFromX (e.position.x);
        }
        void mouseDrag (const juce::MouseEvent& e) override { if (dragging) setFromX (e.position.x); }
        void mouseUp (const juce::MouseEvent&) override { if (dragging && prm != nullptr) prm->endChangeGesture(); dragging = false; }
        void mouseDoubleClick (const juce::MouseEvent&) override
        {
            if (prm == nullptr) return;
            prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (proc.info (index).def)); prm->endChangeGesture();
        }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
        {
            if (prm == nullptr || w.deltaY == 0.0f) return;
            prm->beginChangeGesture(); prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, prm->getValue() + (w.deltaY > 0 ? 0.02f : -0.02f))); prm->endChangeGesture();
        }
        float labelW = 44.0f, pillW = 70.0f;
        juce::Rectangle<float> trackRect() const { return track(); }
        juce::Rectangle<float> pillRect() const { return { (float) getWidth() - pillW, getHeight() * 0.5f - 9.0f, pillW - 2.0f, 18.0f }; }
    private:
        bool atMax() const { return dark && prm != nullptr && prm->convertTo0to1 (proc.getParam (index)) >= 0.985f; }
        juce::Rectangle<float> track() const { return { labelW, getHeight() * 0.5f - 2.0f, (float) getWidth() - labelW - pillW - 10.0f, 4.0f }; }
        void setFromX (float x) { if (prm != nullptr) { const auto tr = track(); prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (x - tr.getX()) / tr.getWidth())); } }
        sk::SkProcessorBase& proc; int index; juce::String label;
        juce::RangedAudioParameter* prm = nullptr; float last = -1.0e9f; bool dragging = false;
    };

    //==========================================================================
    // The window. A plugin adds panels, captions, keys, dials and screens in its constructor and overrides tick() / levels().
    class Console : public juce::Component, private juce::Timer
    {
    public:
        static constexpr int kW = 900, kH = 624;

        Console (sk::SkProcessorBase& p, const juce::String& title, const juce::String& subtitle, int width = kW, int height = kH) : proc (p), name (title), sub (subtitle)
        {
            { int m = sk::skinpref::pick (proc.state->state.hasProperty ("skinMode") ? (int) proc.state->state.getProperty ("skinMode") : ((bool) proc.state->state.getProperty ("darkSkin", false) ? 1 : 0)); if (m == 2 && ! hwOffered) m = 1; applyMode (m); }
            skc::applyStyle();
            lnf.refresh();
            setLookAndFeel (&lnf);
            setSize (width, height);
            setWantsKeyboardFocus (false);

            brand.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r)
            {
                if (sk::slate::kBook) { sk::slate::namePlate (g, r, name, sub, kText, kTextDim); return; }
                g.setColour (kText); g.setFont (mono (17.0f)); g.drawText (name.toUpperCase(), r.withTrimmedLeft (12.0f).withTrimmedBottom (8.0f), juce::Justification::centredLeft, false);
                g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText (sub.toUpperCase(), r.withTrimmedLeft (13.0f).withTrimmedTop (r.getHeight() - 11.0f), juce::Justification::centredLeft, false);
            };
            addAndMakeVisible (brand);
            presetScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r)
            {
                const int i = proc.getPresetIndex();
                juce::String n = juce::isPositiveAndBelow (i, proc.numPresets()) ? proc.presetName (i) : juce::String ("Custom");
                if (proc.presetIsEdited()) n << " *";
                g.setColour (kTextDim); g.setFont (mono (10.0f)); g.drawText (juce::String (i + 1).paddedLeft ('0', 2), r.withTrimmedLeft (10.0f), juce::Justification::centredLeft, false);
                g.setColour (kText); g.setFont (mono (12.0f)); g.drawText (n.toUpperCase(), r.withTrimmedLeft (34.0f).withTrimmedRight (8.0f), juce::Justification::centredLeft, true);
            };
            addAndMakeVisible (presetScreen);
            presetScreen.setInterceptsMouseClicks (true, false);
            presetScreen.setMouseCursor (juce::MouseCursor::PointingHandCursor);
            presetScreen.addMouseListener (this, false);
            prevKey.text = "<"; nextKey.text = ">"; prevKey.font = nextKey.font = 14.0f;
            prevKey.setTooltip ("Previous preset"); nextKey.setTooltip ("Next preset");
            prevKey.onClick = [this] { const int n = proc.numPresets(); if (n > 0) proc.applyPreset ((juce::jmax (0, proc.getPresetIndex()) + n - 1) % n); };   // (-1 = no preset: < goes to the last one)
            nextKey.onClick = [this] { const int n = proc.numPresets(); if (n > 0) proc.applyPreset ((proc.getPresetIndex() + 1) % n); };
            addAndMakeVisible (prevKey); addAndMakeVisible (nextKey);
            bypassKey.text = "BYPASS"; bypassKey.lit = kRed; bypassKey.font = 11.0f;
            bypassKey.isOn = [this] { auto* b = proc.state->getParameter ("bypass"); return b != nullptr && b->getValue() > 0.5f; };
            bypassKey.onClick = [this] { flip ("bypass"); };
            bypassKey.setTooltip ("Pass the sound through untouched.");
            addAndMakeVisible (bypassKey);
            proc.recheckLicense();                                                 // a paid plugin: ENTER KEY until a key is given (the same dialog as the other paid plugins)
            licenceKey.text = "ENTER KEY"; licenceKey.font = 10.0f; licenceKey.lit = kRed;
            licenceKey.isOn = [] { return true; };
            licenceKey.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
            licenceKey.onClick = [this]
            {
                sk::lic::showDialog (*this, proc.getName(), [this] (const juce::String& k) { return proc.activateLicense (k); }, [this] { licenceKey.setVisible (false); });
            };
            addChildComponent (licenceKey);
            licenceKey.setVisible (! proc.licensed.load());
            auto modeNow = [] { return hw ? 2 : (dark ? 1 : 0); };
            auto nextText = [this, modeNow] { const int m = modeNow(); return juce::String (m == 0 ? "DARK" : (m == 1 && hwOffered ? "HW" : "LIGHT")); };
            skinKey.font = 9.5f; skinKey.isOn = [] { return dark; };
            skinKey.text = nextText();
            skinKey.setTooltip (hwOffered ? "Cycle the look: cream console, dark slate, pale hardware. Every console window on this computer opens in it." : "Switch between the cream console and the dark one. Every console window on this computer opens in it.");
            skinKey.onClick = [this, modeNow, nextText]
            {
                const int m = modeNow(), nx = m == 0 ? 1 : (m == 1 && hwOffered ? 2 : 0);
                applyMode (nx);
                sk::slate::haunt().open(); panelCache = {};
                proc.state->state.setProperty ("darkSkin", dark, nullptr); proc.state->state.setProperty ("skinMode", nx, nullptr); sk::skinpref::save (nx);
                skinKey.text = nextText();
                repaint();
            };
            addAndMakeVisible (skinKey);
            helpButton.accent = [] { return kLit; };
            helpButton.ink = [] { return kText; };
            helpButton.edge = [] { return kInkDim; };
            helpButton.fill = [] { return kScreen; };
            addAndMakeVisible (helpButton);
            tooltips.palette = []   // the tip card in the skin: cream with ink in LIGHT (and HARDWARE), the slate's well in DARK
            {
                const bool slate = dark && ! hw;
                return sk::help::TipPalette { slate ? kWell : kCreamHi, kInk, slate ? kLit : kArc };
            };
            brand.setBounds (30, 19, 190, 30);
            prevKey.setBounds (234, 20, 34, 28); presetScreen.setBounds (272, 19, 164, 30); nextKey.setBounds (440, 20, 32, 28); randKey.setBounds (476, 20, 32, 28);
            randKey.text = "RND"; randKey.font = 8.5f; randKey.isOn = [] { return false; };
            randKey.onClick = [this] { randomisePage(); };
            randKey.onRightClick = [this] { randMenu(); };
            randKey.setTooltip ("Randomise this page: every dial and choice key on it moves to a random value in a safe range. Right-click a dial or a key to lock it (a padlock shows). Output, Ceiling, Solo, Mute and the like are never moved. Right-click RND to undo the last random or unlock the page.");
            addAndMakeVisible (randKey);
            pageKey1.text = "MAIN"; pageKey2.text = "EXTRAS"; pageKey1.font = pageKey2.font = 9.0f;
            pageKey1.isOn = [this] { return page == 0; }; pageKey2.isOn = [this] { return page == 1; };
            pageKey1.onClick = [this] { setPage (0); }; pageKey2.onClick = [this] { setPage (1); };
            pageKey1.setTooltip ("The main page."); pageKey2.setTooltip ("The extras page: more settings for this plugin, saved with the preset.");
            pageKey1.setBounds (512, 20, 44, 28); pageKey2.setBounds (558, 20, 50, 28);
            addAndMakeVisible (pageKey1); addAndMakeVisible (pageKey2);
            thirdKey.font = 8.5f; thirdKey.screenStyle = true; thirdKey.isOn = [this] { return page == gamePage(); }; thirdKey.onClick = [this] { setPage (gamePage()); };
            thirdKey.setBounds (164, 21, 52, 16); addChildComponent (thirdKey);            // in the title screen, top right: shown by thirdPageKey()
            helpButton.setBounds (612, 21, 26, 26);
            licenceKey.setBounds (648, 20, 80, 28);
            skinKey.setBounds (734, 20, 50, 28);
            bypassKey.setBounds (790, 20, 80, 28);
            if (proc.binauralOffered())                                              // the monitor key (SkMonitor.h): Binaural, Lo/Ro, Lt/Rt, Mono; saved with the session
            {
                licenceKey.setBounds (646, 20, 64, 28); binKey.setBounds (714, 20, 46, 28); skinKey.setBounds (764, 20, 46, 28); bypassKey.setBounds (814, 20, 56, 28);
                binKey.text = sk::mon::keyText (proc.getMonitor()); binKey.font = 9.0f; binKey.lit = kLit;
                binKey.isOn = [this] { return proc.getMonitor() != sk::mon::off; };
                binKey.onClick = [this] { monitorMenu(); };
                binKey.setTooltip ("Monitor: how you hear the output. Binaural folds the speakers to your ears (headphones); Lo/Ro and Lt/Rt are the standard stereo fold-downs; Mono is a phone or TV speaker. On a stereo track the plugin runs as virtual 7.1 for each of them, so rotate, orbit and room placement can be heard. Monitoring only: set it to Off before you bounce.");
                addAndMakeVisible (binKey);
            }
            panels.push_back ({ { 20, 14, 860, 40 }, false, -1 });                         // the header plate (on every page)
            sk::slate::haunt().open();
            startTimerHz (30);
        }
        ~Console() override { stopTimer(); removeMouseListener (&watch); setLookAndFeel (nullptr); }

        // ---- UNDO and REDO (opt-in). The settings are looked at 30 times a second; when they have stood still for a moment after a click or the wheel in the
        // window, that is a step. A change nobody made here (automation, the host) moves the present without making one. Solo, Listen, Learn, Export and
        // the like are left as they are. The steps are the processor's, so closing the window keeps them.
        void undoKeys (juce::Rectangle<int> undoAt, juce::Rectangle<int> redoAt)
        {
            undoOn = true;
            undone.clear();
            for (int i = 0; i < proc.numParams() + 3; ++i) undone.push_back (undoKeeps (i));
            undoKey.text = "UNDO"; redoKey.text = "REDO";
            for (auto* k : { &undoKey, &redoKey }) { k->font = 9.0f; k->isOn = [] { return false; }; addAndMakeVisible (*k); }
            undoKey.setBounds (undoAt); redoKey.setBounds (redoAt);
            undoKey.enabledIf = [this] { return canUndo(); };
            redoKey.enabledIf = [this] { return ! proc.redoStack.empty(); };
            undoKey.onClick = [this] { undoStep (true); }; redoKey.onClick = [this] { undoStep (false); };
            undoKey.setTooltip ("Takes back your last change in this window."); redoKey.setTooltip ("Puts the change back.");
            addMouseListener (&watch, true);
        }
        // ---- A and B (opt-in): two settings to compare, kept with the project (SkAB.h). A click switches; a right-click copies the one you hear to the other.
        void abKeys (juce::Rectangle<int> aAt, juce::Rectangle<int> bAt)
        {
            ab = std::make_unique<sk::ABSlots> (proc);
            ab->leaves = [this] (int i) { return ! undoKeeps (i); };
            for (int s = 0; s < 2; ++s)
            {
                auto& k = abKey[s];
                k.text = s == 0 ? "A" : "B"; k.font = 9.5f;
                k.isOn = [this, s] { return ab->active() == s; };
                k.onClick = [this, s] { abSelect (s); };
                k.onRightClick = [this] { abCopy(); };
                k.setTooltip (juce::String ("Setting ") + (s == 0 ? "A" : "B") + " of two to compare. Click to switch. Right-click copies what you hear to the other one.");
                addAndMakeVisible (k);
            }
            abKey[0].setBounds (aAt); abKey[1].setBounds (bAt);
        }
        static const char* abPresetKey (int s) { return s == 0 ? "abPresetA" : "abPresetB"; }
        void abSelect (int s)
        {
            if (s == ab->active()) return;
            proc.state->state.setProperty (abPresetKey (ab->active()), proc.getPresetIndex(), nullptr);
            ab->select (s);
            if (const auto v = proc.state->state.getProperty (abPresetKey (s)); ! v.isVoid()) proc.showPreset ((int) v);
            proc.undoStack.clear(); proc.redoStack.clear(); proc.undoSnap.clear(); changing = false; touchTicks = 0;   // (Undo never crosses from one to the other)
            abSwitched();
            for (auto& k : abKey) k.repaint();
            repaint();
        }
        void abCopy()
        {
            ab->copyToOther();
            proc.state->state.setProperty (abPresetKey (1 - ab->active()), proc.getPresetIndex(), nullptr);
        }
        bool undoKeeps (int i) const    // what UNDO and A/B set back: not Solo, Listen and the like
        {
            const juce::String nm (proc.info (i).name); bool keep = true;
            for (const char* w : { "Solo", "Listen", "Learn", "Bypass", "Export", "Purge" }) keep = keep && ! nm.contains (w);
            return keep;
        }
        virtual void abSwitched() {}   // a window with an Undo of its own starts it afresh here (Chisel)

        std::vector<float> settingsNow() const
        {
            std::vector<float> v (undone.size() + 1, 0.0f);
            for (size_t i = 0; i < undone.size(); ++i) if (undone[i]) v[i] = proc.getParam ((int) i);
            v.back() = (float) proc.getPresetIndex();
            return v;
        }
        bool canUndo() const { return ! proc.undoStack.empty() || ((changing || touchTicks > 0) && proc.undoSnap.size() == undone.size() + 1 && settingsNow() != proc.undoSnap); }   // (a change made a moment ago counts too)
        void pushUndo (const std::vector<float>& v)
        {
            proc.undoStack.push_back (v);
            if (proc.undoStack.size() > 100) proc.undoStack.erase (proc.undoStack.begin());
            proc.redoStack.clear();
        }
        void historyTick()
        {
            if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) { stillTicks = 0; return; }   // mid-gesture
            if (juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0) { touchTicks = 45; return; }   // a menu is open
            auto now = settingsNow(); auto& at = proc.undoSnap;
            if (at.size() != now.size()) { at = now; seen = std::move (now); changing = false; return; }
            if (touchTicks > 0) --touchTicks;
            if (now != seen) { changing = changing || touchTicks > 0; seen = std::move (now); stillTicks = 0; return; }
            if (now == at) { changing = false; return; }
            if (++stillTicks < 6) return;
            if (changing) pushUndo (at);
            at = std::move (now); changing = false; stillTicks = 0;
        }
        void undoStep (bool back)
        {
            const auto now = settingsNow(); auto& at = proc.undoSnap;
            if (at.size() == now.size() && now != at && (changing || touchTicks > 0)) { pushUndo (at); at = now; }   // a change not yet noted
            auto& from = back ? proc.undoStack : proc.redoStack;
            auto& to = back ? proc.redoStack : proc.undoStack;
            if (from.empty() || from.back().size() != now.size()) return;
            const auto target = from.back(); from.pop_back(); to.push_back (now);
            for (size_t i = 0; i < undone.size(); ++i) if (undone[i] && std::abs (proc.getParam ((int) i) - target[i]) > 1.0e-6f) proc.setParamFromUi ((int) i, target[i]);
            proc.showPreset (juce::roundToInt (target.back()));
            at = settingsNow(); seen = at; changing = false; touchTicks = 0; stillTicks = 0; repaint();
        }

        // ---- THE PATH PAD (opt-in; see GlassHit). glass() makes the glass screen on the current page: pad() draws the middle; the cells made after it
        // (valueCell, choiceCell, actionCell, infoCell at cellRect()) are drawn on it. footFaders() puts Mix and Output on the strip at the foot of every page.
        inline static const juce::Colour kLiveMark { 0xffffc46b };
        struct GlassCell { juce::Rectangle<int> r; const Screen* on = nullptr; std::function<juce::String()> top, big, bot; std::function<float()> gauge; std::function<bool()> lit, grey; std::function<float()> live; };
        static constexpr int kCellW = 102;
        static juce::Rectangle<int> cellRect (juce::Rectangle<int> glass, bool right, int row, int rows = 3)
        {
            const int h0 = (glass.getHeight() - 2) / rows;
            return { right ? glass.getRight() - kCellW : glass.getX() + 1, glass.getY() + 1 + row * h0, kCellW - 1, row == rows - 1 ? glass.getHeight() - 2 - (rows - 1) * h0 : h0 };
        }
        // the pad between the cells (a side with no cells gives its room to the pad)
        static juce::Rectangle<int> padRect (juce::Rectangle<int> glass, bool cellsLeft = true, bool cellsRight = true)
        {
            const int l = cellsLeft ? kCellW + 1 : 2, r = cellsRight ? kCellW + 1 : 2;
            return { glass.getX() + l, glass.getY() + 2, glass.getWidth() - l - r, glass.getHeight() - 4 };
        }
        Screen* glass (juce::Rectangle<int> gr, std::function<void (juce::Graphics&, juce::Rectangle<float>)> pad, bool cellsLeft = true, bool cellsRight = true)
        {
            Screen* sp = screen (gr, {});
            const auto padLocal = (padRect (gr, cellsLeft, cellsRight) - gr.getPosition()).toFloat();
            sp->draw = [this, gr, pad, padLocal, cellsLeft, cellsRight, sp] (juce::Graphics& g, juce::Rectangle<float> in)
            {
                g.setColour (kTextDim.withAlpha (0.10f));
                for (float y = in.getY() + 8.0f; y < in.getBottom(); y += 16.0f)
                    for (float x = padLocal.getX() + 6.0f; x < padLocal.getRight() - 2.0f; x += 16.0f) g.fillRect (x, y, 1.0f, 1.0f);
                g.setColour (kTextDim.withAlpha (0.28f));
                if (cellsLeft) g.fillRect ((float) kCellW, in.getY(), 1.0f, in.getHeight());
                if (cellsRight) g.fillRect ((float) gr.getWidth() - kCellW - 1.0f, in.getY(), 1.0f, in.getHeight());
                for (const auto& c : glassCells)
                    if (c.on == sp) drawGlassCell (g, (c.r - gr.getPosition()).toFloat(), c, c.r.getBottom() >= gr.getBottom() - 3);
                if (pad) { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (padLocal.toNearestInt()); pad (g, padLocal); }
                if (dark) sk::slate::cracks (g, in);
            };
            currentGlass = sp;
            return sp;
        }
        GlassHit* glassHit (juce::Rectangle<int> r)
        {
            auto h = std::make_unique<GlassHit>(); h->proc = &proc; h->setBounds (r);
            addAndMakeVisible (*h); reg (*h);
            glassHits.push_back (std::move (h)); return glassHits.back().get();
        }
        GlassHit* addCell (GlassCell c, bool interactive = true)
        {
            c.on = currentGlass; const auto r = c.r;
            glassCells.push_back (std::move (c));
            return interactive ? glassHit (r) : nullptr;
        }
        // a hit that drags a parameter up and down (a cell, or any screen that shows a value)
        void makeValue (GlassHit* h, std::function<int()> param)
        {
            h->param = std::move (param); h->setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
            h->onDown = [this, h] (const juce::MouseEvent&) { if (auto* p = paramOf (h->paramIndex())) { h->startNorm = p->getValue(); p->beginChangeGesture(); h->gest = p; } };
            h->onDrag = [h] (const juce::MouseEvent& e) { if (h->gest != nullptr) h->gest->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, h->startNorm - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 700.0f : 170.0f))); };
            h->onUp = [h] (const juce::MouseEvent&) { if (h->gest != nullptr) h->gest->endChangeGesture(); h->gest = nullptr; };
            h->onDouble = [this, h] (const juce::MouseEvent&) { const int i = h->paramIndex(); if (auto* p = paramOf (i)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (proc.info (i).def)); p->endChangeGesture(); } };
            h->onWheel = [this, h] (const juce::MouseEvent&, float dy) { if (dy == 0.0f) return; if (auto* p = paramOf (h->paramIndex())) { p->beginChangeGesture(); p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, p->getValue() + (dy > 0 ? 0.03f : -0.03f))); p->endChangeGesture(); } };
        }
        GlassHit* valueCell (juce::Rectangle<int> r, const juce::String& top, std::function<int()> param, std::function<bool()> grey = {})
        {
            GlassCell c; c.r = r; c.top = [top] { return top; }; c.grey = std::move (grey);
            c.big = [this, param] { const int i = param(); return skc::formatValue (proc.info (i), proc.getParam (i)).toUpperCase(); };
            c.gauge = [this, param] { return normOf (param()); };
            auto* h = addCell (std::move (c));
            makeValue (h, param);
            h->setTooltip (proc.paramHelp (h->paramIndex()) + " Drag up and down; double-click resets; right-click locks it from RND.");
            sk::help::setTipTitle (*h, juce::String (proc.info (h->paramIndex()).name));   // the tip card's heading
            return h;
        }
        GlassHit* valueCell (juce::Rectangle<int> r, const juce::String& top, int param, std::function<bool()> grey = {}) { return valueCell (r, top, [param] { return param; }, std::move (grey)); }
        GlassHit* choiceCell (juce::Rectangle<int> r, const juce::String& top, int param, std::function<bool()> grey = {})
        {
            GlassCell c; c.r = r; c.top = [top] { return top; }; c.grey = std::move (grey);
            c.big = [this, param] { return choiceText (param); };
            c.bot = [] { return juce::String ("CLICK TO CHOOSE"); };
            c.lit = [] { return true; };
            auto* h = addCell (std::move (c));
            h->param = [param] { return param; };
            h->setTooltip (proc.paramHelp (param) + " Click to choose.");
            sk::help::setTipTitle (*h, juce::String (proc.info (param).name));   // the tip card's heading
            h->onUp = [this, h, param] (const juce::MouseEvent& e)
            {
                if (! h->getLocalBounds().contains (e.getPosition())) return;
                const auto& pi = proc.info (param); const int cur = juce::roundToInt (proc.getParam (param));
                juce::PopupMenu m;
                for (int i = 0; i < pi.numChoices; ++i) m.addItem (i + 1, juce::String (pi.choices[i]), true, i == cur);
                m.setLookAndFeel (&getLookAndFeel());
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (h), [this, param] (int res) { if (res > 0) proc.setParamFromUi (param, (float) (res - 1)); });
            };
            return h;
        }
        // a switch: lit while the parameter is on, a click flips it
        GlassHit* toggleCell (juce::Rectangle<int> r, const juce::String& top, int param, const juce::String& onText = "ON", const juce::String& offText = "OFF")
        {
            auto* h = actionCell (r, top, [this, param, onText, offText] { return proc.getParam (param) > 0.5f ? onText : offText; }, [] { return juce::String ("CLICK"); },
                                  [this, param] { return proc.getParam (param) > 0.5f; }, [this, param] { flip (proc.info (param).id); }, proc.paramHelp (param));
            h->param = [param] { return param; };
            return h;
        }
        GlassHit* actionCell (juce::Rectangle<int> r, const juce::String& top, std::function<juce::String()> big, std::function<juce::String()> bot, std::function<bool()> lit, std::function<void()> click, const juce::String& tip)
        {
            GlassCell c; c.r = r; c.top = [top] { return top; }; c.big = std::move (big); c.bot = std::move (bot); c.lit = std::move (lit);
            auto* h = addCell (std::move (c));
            h->setTooltip (tip);
            h->onUp = [h, click] (const juce::MouseEvent& e) { if (h->getLocalBounds().contains (e.getPosition()) && click) click(); };
            return h;
        }
        // a cell that only shows something (no mouse)
        void infoCell (juce::Rectangle<int> r, const juce::String& top, std::function<juce::String()> big, std::function<juce::String()> bot = {}, std::function<float()> gauge = {})
        {
            GlassCell c; c.r = r; c.top = [top] { return top; }; c.big = std::move (big); c.bot = std::move (bot); c.gauge = std::move (gauge);
            addCell (std::move (c), false);
        }
        juce::String choiceText (int param) const
        {
            const auto& pi = proc.info (param); const int i = juce::roundToInt (proc.getParam (param));
            return juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        }
        juce::RangedAudioParameter* paramOf (int i) const { return i >= 0 ? proc.state->getParameter (proc.info (i).id) : nullptr; }
        float normOf (int i) const { auto* p = paramOf (i); return p != nullptr ? p->convertTo0to1 (proc.getParam (i)) : 0.0f; }
        // the strip at the foot of every page (y 548 to 588 in a 624 high window): Mix on the left, Output on the right. A key between them is the window's own.
        // keyGap: room between them for the window's own key (x 404 to 484 with 80)
        void footFaders (int mixParam, int outParam, int y = 548, int keyGap = 0)
        {
            panels.push_back ({ { 20.0f, (float) y, 860.0f, 40.0f }, true, -1 });
            const int w = keyGap > 0 ? 380 - (keyGap + 24) / 2 : 380;
            if (mixParam >= 0) { auto f = std::make_unique<Fader> (proc, mixParam, "MIX"); f->foot = true; f->setBounds (32, y + 4, w, 32); addAndMakeVisible (*f); faders.push_back (std::move (f)); }
            if (outParam >= 0) { auto f = std::make_unique<Fader> (proc, outParam, "OUTPUT"); f->foot = true; f->rnd = false; f->labelW = 56.0f; f->setBounds (868 - w, y + 4, w, 32); addAndMakeVisible (*f); faders.push_back (std::move (f)); }
        }
        // a long fader of the path pad's kind on the current page (in a card)
        Fader* fader (int param, const juce::String& lbl, juce::Rectangle<int> b, float labelW = 44.0f)
        {
            auto f = std::make_unique<Fader> (proc, param, lbl); f->labelW = labelW; f->setBounds (b);
            addAndMakeVisible (*f); reg (*f); faders.push_back (std::move (f)); return faders.back().get();
        }
        // a panel on the current page with a caption at its top left (a card)
        void card (juce::Rectangle<float> r, const juce::String& title, const juce::String& dimNote = {})
        {
            panel (r);
            if (title.isNotEmpty()) label (title, { r.getX() + 12.0f, r.getY() + 5.0f, r.getWidth() * 0.6f, 14.0f });
            if (dimNote.isNotEmpty()) label (dimNote, { r.getX() + r.getWidth() * 0.4f, r.getY() + 5.0f, r.getWidth() * 0.6f - 12.0f, 14.0f }, true, juce::Justification::centredRight);
        }
        void drawGlassCell (juce::Graphics& g, juce::Rectangle<float> r, const GlassCell& c, bool lastRow)
        {
            const auto lit = dark ? sk::slate::emberHi : kLit;
            const bool on = c.lit && c.lit();
            const float alpha = c.grey && c.grey() ? 0.38f : 1.0f;
            if (! lastRow) { g.setColour (kTextDim.withAlpha (0.28f)); g.fillRect (r.getX() + 8.0f, r.getBottom() - 0.5f, r.getWidth() - 16.0f, 1.0f); }
            const juce::String top = c.top ? c.top() : juce::String();
            g.setColour (kTextDim.withMultipliedAlpha (alpha)); g.setFont (mono (8.5f));
            g.drawText (dark ? sk::slate::corrupt (top, (int) r.getX() * 17 + (int) r.getY()) : top, r.reduced (9.0f, 6.0f).withHeight (12.0f), juce::Justification::centredLeft, false);
            const bool small = r.getHeight() < 60.0f;
            if (c.big)
            {
                const juce::String b = c.big();
                const auto br = juce::Rectangle<float> (r.getX() + 4.0f, r.getY() + (small ? 16.0f : 20.0f), r.getWidth() - 8.0f, r.getHeight() - (small ? 30.0f : 40.0f));
                if (on && alpha > 0.5f) sk::slate::halo (g, br.getCentre(), 20.0f, lit, 0.12f);
                g.setColour ((on ? lit : kText).withMultipliedAlpha (alpha)); g.setFont (mono (b.length() > 7 ? 11.0f : (b.length() > 4 ? 14.0f : (small ? 15.0f : 18.0f))));
                g.drawFittedText (b, br.toNearestInt(), juce::Justification::centred, 2, 0.8f);
            }
            if (c.gauge)
            {
                const float v = juce::jlimit (0.0f, 1.0f, c.gauge());
                const juce::Rectangle<float> tr (r.getX() + 12.0f, r.getBottom() - (small ? 9.0f : 15.0f), r.getWidth() - 24.0f, small ? 3.0f : 4.0f);
                g.setColour (kTextDim.withAlpha (0.25f * alpha)); g.fillRoundedRectangle (tr, 2.0f);
                g.setColour (lit.withAlpha (0.9f * alpha)); g.fillRoundedRectangle (tr.withWidth (juce::jmax (2.0f, tr.getWidth() * v)), 2.0f);
                if (c.live) { const float q = c.live(); if (q >= 0.0f) { const float x = tr.getX() + tr.getWidth() * juce::jlimit (0.0f, 1.0f, q), x0 = tr.getX() + tr.getWidth() * v; g.setColour (kLiveMark.withAlpha (0.55f)); g.fillRect (juce::Rectangle<float> (std::min (x, x0), tr.getY(), std::abs (x - x0), tr.getHeight()));
                    sk::slate::halo (g, { x, tr.getCentreY() }, 9.0f, kLiveMark, 0.5f); g.setColour (kLiveMark); g.fillEllipse (x - 3.5f, tr.getCentreY() - 3.5f, 7.0f, 7.0f); } }
                if (dark && v >= 0.985f && alpha > 0.5f) maxRunes (g, { tr.getRight() - 4.0f, tr.getY() - 2.0f }, (int) r.getY() + (int) r.getX(), 22.0f);   // runes off a cell at its maximum, as off a dial
            }
            else if (c.bot && ! small)
            {
                g.setColour (kTextDim.withMultipliedAlpha (alpha)); g.setFont (mono (8.0f));
                g.drawText (c.bot(), juce::Rectangle<float> (r.getX(), r.getBottom() - 19.0f, r.getWidth(), 12.0f), juce::Justification::centred, false);
            }
        }

        // ---- building blocks for the derived window
        void panel (juce::Rectangle<float> r, bool isWell = false) { panels.push_back ({ r, isWell, building }); }
        void label (const juce::String& t, juce::Rectangle<float> r, bool dim = false, juce::Justification j = juce::Justification::centredLeft) { caps.push_back ({ t, r, dim, j, building }); }
        // PAGES. Everything made after beginPage (n) belongs to page n (0 = main, 1 = extras); reg() adds a component of your own to the current page.
        void beginPage (int p) { building = p; }
        void reg (juce::Component& c) { pageOf.push_back ({ &c, building }); c.setVisible (shows (building)); }
        // opt-in: pages that are tabs of one main page. What is made after beginPage (kTabs) shows on each of tabPages (fill it first, in the constructor),
        // so the graph over the tabs is one component; each tab still has its own plate, panels and RND (Chisel)
        static constexpr int kTabs = 100; std::vector<int> tabPages;
        bool isTab (int p) const { return std::find (tabPages.begin(), tabPages.end(), p) != tabPages.end(); }
        bool shows (int p) const { return p == page || (p == kTabs && isTab (page)); }
        virtual bool rndShared() const { return true; }                                        // does RND move what the tabs share while this tab is open?
        void setPage (int p)
        {
            page = p; panelCache = {}; closePop();
            for (auto& e : pageOf) e.c->setVisible (shows (e.page));
            for (auto* k : { &pageKey1, &pageKey2, &thirdKey }) k->refresh();
            repaint();
        }
        int getPage() const { return page; }

        // ---- the path strip (opt-in; call it last in the constructor). A strip of blocks sits above every page; on EXTRAS and GAME the main page's top screen is
        // shown again below it, small, so a dial there is watched on the graph it changes; on MAIN that screen grows by the room the shared graph takes. The page
        // content moves down: add kPathShift to the window's height (the editor's kH) before the editor is made.
        static constexpr int kPathStrip = 88, kPathGraph = 126, kPathShift = kPathStrip + kPathGraph;
        // the page numbers when a window has more than three (Vane: 0 main, 1 extras, 2 export, 3 game): the strip's page letter of each page (pathBit: 0 M, 1 E, 2 G)
        std::vector<int> pathBits;
        int pathBit (int pg) const { return pg < (int) pathBits.size() ? pathBits[(size_t) pg] : juce::jmin (pg, 2); }
        int pageCount() const { return juce::jmax (3, (int) pathBits.size()); }
        int gamePage() const { for (int i = 0; i < pageCount(); ++i) if (pathBit (i) == 2) return i; return 2; }
        int pathTarget (const sk::path::Block& b, int current) const
        {
            for (int k = 1; k <= pageCount(); ++k) { const int p = (current + k) % pageCount(); if (b.pages & (1 << pathBit (p))) return p; }
            return -1;
        }
        struct PathSetup
        {
            std::function<std::vector<sk::path::Block>()> blocks;                                  // the blocks, from the plugin's parameters (kept in a table, one line a block)
            std::function<void (juce::Graphics&, juce::Rectangle<float>)> topDraw;                  // draws what the main page's top screen shows (used small on the other pages)
            int splitY = 0;                                                                         // main page: things at or below this y move down by the graph's room
            std::vector<juce::Component*> stretch;                                                  // the main page's top screens that grow by that room
            std::function<float()> inLevel;                                                         // 0..1, for the IN block (may be empty)
            const char* thirdLegend = "G GAME"; const char* thirdLetters = "MEG";                   // the third page's legend and tag letter (Chisel: "B BANDS", "MEB")
            std::function<bool (int page, juce::Graphics&, juce::Rectangle<float>)> pageDraw;       // optional: draws the shared graph of one page itself (return true), or draws nothing there (return true and do nothing)
            std::vector<int> noGraph;                                                               // pages that get no shared graph (the strip alone), e.g. Vane's export page
        };
        void pathStrip (PathSetup s)
        {
            pathSetup = std::move (s);
            const int E = kPathGraph;
            auto isStretch = [this] (juce::Component* c) { return std::find (pathSetup.stretch.begin(), pathSetup.stretch.end(), c) != pathSetup.stretch.end(); };
            for (auto& e : pageOf)
            {
                auto b = e.c->getBounds();
                if (e.page == 0)
                {
                    if (isStretch (e.c)) b.setHeight (b.getHeight() + E);
                    else if (b.getY() >= pathSetup.splitY) b = b.translated (0, E);
                    b = b.translated (0, kPathStrip);
                }
                else b = b.translated (0, kPathShift);
                e.c->setBounds (b);
            }
            for (auto& p : panels)
            {
                if (p.page == -1) continue;
                if (p.page == 0)
                {
                    if (p.r.getY() >= (float) pathSetup.splitY) p.r.translate (0.0f, (float) E);
                    else if (p.r.getY() >= 64.0f && p.r.getBottom() >= (float) pathSetup.splitY - 1.0f) p.r.setHeight (p.r.getHeight() + (float) E);
                    p.r.translate (0.0f, (float) kPathStrip);
                }
                else p.r.translate (0.0f, (float) kPathShift);
            }
            for (auto& c : caps)
            {
                if (c.page == -1) continue;
                if (c.page == 0) c.r.translate (0.0f, (float) (kPathStrip + (c.r.getY() >= (float) pathSetup.splitY ? E : 0)));
                else c.r.translate (0.0f, (float) kPathShift);
            }
            panels.push_back ({ { 20, 62, 860, 82 }, false, -1 });
            for (int pg = 1; pg < pageCount(); ++pg) if (std::find (pathSetup.noGraph.begin(), pathSetup.noGraph.end(), pg) == pathSetup.noGraph.end()) panels.push_back ({ { 20, 150, 860, (float) kPathGraph }, false, pg });
            // the strip (every page) and the shared graph (EXTRAS and GAME)
            auto strip = std::make_unique<Screen>();
            strip->draw = [this] (juce::Graphics& g, juce::Rectangle<float> r)
            {
                sk::path::Colours c;
                c.text = kText; c.dim = kTextDim; c.accent = dark ? sk::slate::emberHi : kLit; c.here = kText;
                c.legend[2] = pathSetup.thirdLegend; c.letters = pathSetup.thirdLetters; c.page[0] = juce::Colour (0xff9fe0b4); c.page[1] = juce::Colour (0xffffc46b); c.page[2] = juce::Colour (0xffff9bb8);
                sk::path::draw (g, r, pathSetup.blocks ? pathSetup.blocks() : std::vector<sk::path::Block>(), pathBit (page), pathSetup.inLevel ? pathSetup.inLevel() : 0.0f, c,
                                mono (9.5f), mono (9.5f, true), mono (8.0f, false), mono (8.0f, true));
            };
            strip->setBounds (28, 68, 844, 76); addAndMakeVisible (*strip); screens.push_back (std::move (strip));
            struct Pick : juce::Component
            {
                std::function<void (juce::Point<float>)> on;
                Pick() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
                void mouseDown (const juce::MouseEvent& e) override { if (on) on (e.position); }
            };
            auto* pk = new Pick();
            pk->on = [this] (juce::Point<float> p)
            {
                const auto bl = pathSetup.blocks ? pathSetup.blocks() : std::vector<sk::path::Block>();
                const int i = sk::path::hit (juce::Rectangle<float> (0, 0, 844, 76), (int) bl.size(), p);
                if (i >= 0) { const int pg = pathTarget (bl[(size_t) i], page); if (pg >= 0) setPage (pg); }
            };
            pk->setBounds (28, 68, 844, 76); pathPick.reset (pk); addAndMakeVisible (*pathPick);
            for (int pg = 1; pg < pageCount(); ++pg)
            {
                if (std::find (pathSetup.noGraph.begin(), pathSetup.noGraph.end(), pg) != pathSetup.noGraph.end()) continue;
                building = pg;
                screen ({ 28, 156, 844, kPathGraph - 14 }, [this, pg] (juce::Graphics& g, juce::Rectangle<float> r) { if (pathSetup.pageDraw && pathSetup.pageDraw (pg, g, r)) return; if (pathSetup.topDraw) pathSetup.topDraw (g, r); });
            }
            building = 0;
            for (auto* k : { &pageKey1, &pageKey2, &thirdKey }) k->toFront (false);
            setPage (page);
        }
        // a key in the title screen that opens page 3 (GAME, or whatever the third page is); call it in the editor's constructor
        void thirdPageKey (const juce::String& text, const juce::String& tip) { thirdKey.text = text; thirdKey.setTooltip (tip); thirdKey.setVisible (true); thirdKey.toFront (false); }
        Key* key (const juce::String& text, juce::Rectangle<int> b, float font, std::function<bool()> on, std::function<void()> click, const juce::String& tip)
        {
            auto k = std::make_unique<Key> (text);
            k->font = font; k->isOn = std::move (on); k->onClick = std::move (click); k->setTooltip (tip); k->setBounds (b);
            addAndMakeVisible (*k); reg (*k); keys.push_back (std::move (k)); return keys.back().get();
        }
        Dial* dial (int param, const juce::String& lbl, juce::Rectangle<int> b)
        {
            auto d = std::make_unique<Dial> (proc, param, lbl);
            auto* dp = d.get();
            dp->lockedFn = [this, dp] { return sk::rnd::isLocked (proc, dp->currentIndex()); };
            dp->onLock = [this, dp] { sk::rnd::toggleLock (proc, dp->currentIndex()); };
            d->setBounds (b); addAndMakeVisible (*d); reg (*d); dials.push_back (std::move (d)); return dials.back().get();
        }
        // a choice key (a cycle key): RND may move it, a right-click locks it. Call it from the plugin's cycleKey().
        void markChoice (Key* k, int param)
        {
            if (k == nullptr) return;
            rndChoices.push_back ({ k, param });
            k->lockedFn = [this, param] { return sk::rnd::isLocked (proc, param); };
            k->onLock = [this, param] { sk::rnd::toggleLock (proc, param); };
        }
        // RND: the dials and choice keys of the page on show
        std::vector<int> pageControls() const
        {
            std::vector<int> out;
            for (auto& e : pageOf)
            {
                if (! shows (e.page) || (e.page == kTabs && ! rndShared())) continue;
                if (auto* d = dynamic_cast<Dial*> (e.c)) { if (d->active() && d->rnd) out.push_back (d->currentIndex()); continue; }
                if (auto* h = dynamic_cast<GlassHit*> (e.c)) { if (h->rnd && h->paramIndex() >= 0) out.push_back (h->paramIndex()); continue; }
                if (auto* f = dynamic_cast<Fader*> (e.c)) { if (f->rnd) out.push_back (f->currentIndex()); continue; }
                for (auto& ck : rndChoices) if (ck.first == e.c) out.push_back (ck.second);
            }
            for (auto& f : faders) if (f->foot && f->rnd) out.push_back (f->currentIndex());   // the path pad's foot faders (on every page)
            return out;
        }
        void randomisePage() { randSession.randomise (proc, pageControls()); repaint(); }
        // ---- the game band (SkGameBand.h): call it on the GAME page where the top graph would be. The game dial (top left), THE GAME SENDS
        // readout with SYNC / SWEEP / sweep time, and the Distance. y 64 to 190, the same place on every console.
        sk::band::Look bandLook() const
        {
            sk::band::Look lk; lk.text = kText; lk.dim = kTextDim; lk.lit = dark ? sk::slate::emberHi : kLit; lk.grid = kTextDim.withAlpha (0.22f);
            lk.font = [] (float h, bool b) { return mono (h, b); }; return lk;
        }
        void gameBand (int param, const juce::String& name)
        {
            panel ({ 20, 64, 128, 126 }); label ("THE GAME DIAL", { 32, 68, 112, 14 });
            dial (param, name, { 26, 84, 116, 102 });
            panel ({ 156, 64, 588, 126 });
            bandWatch = std::make_unique<sk::band::Watch> (proc, param); bandName = name;
            auto* sc = screen ({ 164, 72, 572, 110 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::band::draw (g, r, *bandWatch, proc, bandName, bandLook()); });
            key ("SYNC", { 304, 154, 52, 22 }, 9.5f, [this] { return bandWatch->isSynced(); }, [this] { bandWatch->setSynced (! bandWatch->isSynced()); repaint(); },
                 "SYNC on: one round of SWEEP lasts bars of the host's tempo and follows the song while it plays. Off: seconds.");
            bandSlider = std::make_unique<sk::band::Slider> (*bandWatch, bandLook());
            bandSlider->setBounds (362, 156, 220, 18); addAndMakeVisible (*bandSlider); reg (*bandSlider);
            key ("SWEEP", { 588, 154, 62, 22 }, 9.5f, [this] { return bandWatch->isSweeping(); }, [this] { bandWatch->toggleSweep(); },
                 "The game dial moves up and down by itself, one round in the time beside it: hear the whole range while you set the rest. Off puts the dial back.");
            bandTime = std::make_unique<sk::band::TimeSlider> (*bandWatch, bandLook());
            bandTime->setBounds (656, 154, 72, 22); addAndMakeVisible (*bandTime); reg (*bandTime);
            bandWatch->onTick = [this, sc] { if (sc->isShowing()) { sc->repaint(); bandSlider->repaint(); bandTime->repaint(); } };
            if (proc.gameDistanceParam() >= 0)
            {
                panel ({ 752, 64, 128, 126 }); label ("DISTANCE", { 764, 68, 112, 14 });
                dial (proc.gameDistanceParam(), "Distance", { 758, 82, 116, 104 });
            }
        }
        void monitorMenu()
        {
            juce::PopupMenu m;
            m.addSectionHeader ("MONITOR (not in the bounce: set Off before you export)");
            for (int i = 0; i < sk::mon::kModes; ++i) m.addItem (i + 1, sk::mon::name (i), true, proc.getMonitor() == i);
            m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&binKey), [this] (int r)
            {
                if (r <= 0) return;
                proc.setMonitor (r - 1); binKey.text = sk::mon::keyText (r - 1); binKey.repaint(); repaint();
            });
        }
        void randMenu()
        {
            juce::PopupMenu m;
            m.addItem (1, "Randomise this page");
            m.addItem (2, "Undo the last random", randSession.canUndo());
            m.addItem (3, "Unlock every control on this page");
            m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&randKey), [this] (int r)
            {
                if (r == 1) randomisePage();
                else if (r == 2) randSession.undoLast (proc);
                else if (r == 3) { sk::rnd::unlockAll (proc, pageControls()); repaint(); }
            });
        }
        Screen* screen (juce::Rectangle<int> b, std::function<void (juce::Graphics&, juce::Rectangle<float>)> draw)
        {
            auto s = std::make_unique<Screen>();
            s->draw = std::move (draw); s->setBounds (b); addAndMakeVisible (*s); reg (*s); screens.push_back (std::move (s)); return screens.back().get();
        }
        // a row of keys that choose a value of a choice parameter (or a toggle's two ends)
        void choiceKeys (int param, const juce::StringArray& names, juce::Rectangle<int> first, int stepX, int stepY, float font)
        {
            for (int i = 0; i < names.size(); ++i)
                markChoice (key (names[i].toUpperCase(), first.translated (i * stepX, i * stepY), font,
                     [this, param, i] { return juce::roundToInt (proc.getParam (param)) == i; }, [this, param, i] { proc.setParamFromUi (param, (float) i); }, proc.paramHelp (param)), param);
        }
        void toggleKey (int param, const juce::String& text, juce::Rectangle<int> b, float font = 11.0f)
        {
            key (text, b, font, [this, param] { return proc.getParam (param) > 0.5f; }, [this, param] { flip (proc.info (param).id); }, proc.paramHelp (param));
        }
        // POPOVERS (opt-in): a small cream panel over the window that holds a few settings, opened by a "..." key. Click outside, or change page, to close it.
        // id = popPanel (title, note, w, h); popDial / popCycle add controls (bounds are inside the panel); popOpener (id, ...) is the "..." key on the current page.
        int popPanel (const juce::String& title, const juce::String& note, int w, int h, juce::Point<int> at)
        {
            if (popLayer.getParentComponent() == nullptr)
            {
                popLayer.draw = [] (juce::Graphics& g, juce::Rectangle<float> b, const juce::String& t, const juce::String& n)
                {
                    cream (g, b, 10.0f);
                    g.setColour (kInk); g.setFont (mono (9.5f)); g.drawText (t, b.withTrimmedLeft (12.0f).withHeight (24.0f), juce::Justification::centredLeft, true);
                    g.setColour (kInkDim); g.setFont (mono (7.5f, false)); g.drawFittedText (n, juce::Rectangle<int> (12, (int) b.getBottom() - 34, (int) b.getWidth() - 24, 30), juce::Justification::topLeft, 3);
                };
                addChildComponent (popLayer);
            }
            const int id = popLayer.add (title, note, { at.x, at.y, w, h }); popPanels.push_back (popLayer.panels.back().get()); return id;
        }
        Dial* popDial (int id, int param, const juce::String& lbl, juce::Rectangle<int> b)
        {
            auto d = std::make_unique<Dial> (proc, param, lbl); d->setBounds (b); popPanels[(size_t) id]->addAndMakeVisible (*d);
            dials.push_back (std::move (d)); return dials.back().get();
        }
        Key* popCycle (int id, int param, juce::Rectangle<int> b)
        {
            auto k = std::make_unique<Key>(); auto* kp = k.get();
            k->font = 9.5f; k->isOn = [] { return false; }; k->setBounds (b);
            k->onClick = [this, param] { sk::slate::pickChoice (proc, param, popCycles); };
            k->setTooltip (proc.paramHelp (param) + " Click to choose.");
            sk::help::setTipTitle (*k, juce::String (proc.info (param).name));   // the tip card's heading
            popPanels[(size_t) id]->addAndMakeVisible (*k); popCycles.push_back ({ kp, param }); keys.push_back (std::move (k)); return kp;
        }
        Key* popToggle (int id, int param, const juce::String& text, juce::Rectangle<int> b, float font = 10.0f)
        {
            auto k = std::make_unique<Key> (text); auto* kp = k.get();
            k->font = font; k->isOn = [this, param] { return proc.getParam (param) > 0.5f; }; k->onClick = [this, param] { flip (proc.info (param).id); };
            k->setTooltip (proc.paramHelp (param)); k->setBounds (b);
            popPanels[(size_t) id]->addAndMakeVisible (*k); keys.push_back (std::move (k)); return kp;
        }
        Key* popOpener (int id, juce::Rectangle<int> b, float font, const juce::String& tip)
        {
            return key ("...", b, font, [] { return false; }, [this, id] { openPop (id); }, tip);
        }
        void openPop (int id) { popLayer.show (id, getLocalBounds()); }
        void closePop() { popLayer.setVisible (false); }

        void flip (const char* id)
        {
            if (auto* prm = proc.state->getParameter (id))
            {
                prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getValue() < 0.5f ? 1.0f : 0.0f); prm->endChangeGesture();
            }
        }

        // ---- what a derived window overrides
        virtual void tick() {}                                                            // every 1/30 s, before the repaint
        virtual void levels (float& level, bool& clipped) { level = 0.0f; clipped = false; }   // for the glow and the cracks (DARK)
        virtual void presetMenu()
        {
            juce::PopupMenu m;
            const int cur = proc.getPresetIndex();
            sk::fillPresetMenu (m, proc, cur);                                            // grouped when the plugin has presetGroups()
            sk::addPresetSaveItems (m, proc, cur);
            sk::clip::addItems (m, proc, proc.getName());                                 // PLACE: copy / paste between consoles (SkPlaceClip.h)
            m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetScreen).withMaximumNumColumns (3),
                             [this] (int r) { if (r <= 0 || sk::handlePresetSave (r, proc, *this) || sk::clip::handle (r, proc, proc.getName())) return; proc.applyPreset (r - 1); });   // 0: dismissed, and the window may be gone already
        }

        void mouseDown (const juce::MouseEvent& e) override { if (e.eventComponent == &presetScreen) presetMenu(); }

        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            auto draw = [this] (juce::Graphics& gg) { for (const auto& p : panels) { if (p.page != -1 && ! shows (p.page)) continue; if (p.isWell) well (gg, p.r); else cream (gg, p.r); } };
            if (show3D())
            {   // the 3D look: the rendered plate (scaled once to the screen's pixels and kept), then the live parts on top
                const float sc = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
                const int pw = (int) std::ceil (b.getWidth() * sc), ph = (int) std::ceil (b.getHeight() * sc);
                if (! plateCache.isValid() || plateCache.getWidth() != pw || plateCacheDark != dark || plateCachePage != page)
                {
                    plateCache = juce::Image (juce::Image::RGB, pw, ph, false);
                    juce::Graphics ig (plateCache); ig.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                    drawPlate (ig, &Plates::base, page, (float) pw, (float) ph);
                    plateCacheDark = dark; plateCachePage = page;
                }
                g.setOpacity (1.0f); g.drawImage (plateCache, b);
            }
            else if (hw)
            {
                g.setGradientFill (juce::ColourGradient (col (0xffd5dbe1), b.getCentreX(), 0.0f, col (0xffb4bec7), b.getCentreX(), b.getBottom(), false));
                g.fillRect (b);
                const float sc = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
                if (! panelCache.isValid() || panelCache.getWidth() != (int) std::ceil (b.getWidth() * sc))
                {
                    panelCache = juce::Image (juce::Image::ARGB, (int) std::ceil (b.getWidth() * sc), (int) std::ceil (b.getHeight() * sc), true);
                    juce::Graphics ig (panelCache); ig.addTransform (juce::AffineTransform::scale (sc)); draw (ig);
                }
                g.drawImage (panelCache, b);
            }
            else if (dark)
            {
                sk::slate::backdrop (g, b);                                       // the glow behind is live (it breathes); the panels and their nails are drawn once and kept
                const float sc = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
                const double nowS = sk::slate::Haunt::now();
                if (! panelCache.isValid() || panelCache.getWidth() != (int) std::ceil (b.getWidth() * sc) || nowS - panelCacheAt > 20.0)
                {
                    panelCache = juce::Image (juce::Image::ARGB, (int) std::ceil (b.getWidth() * sc), (int) std::ceil (b.getHeight() * sc), true);
                    juce::Graphics ig (panelCache); ig.addTransform (juce::AffineTransform::scale (sc));
                    draw (ig); sk::slate::windowNails (ig, b);
                    panelCacheAt = nowS;
                }
                g.drawImage (panelCache, b);
            }
            else
            {
                g.setGradientFill (juce::ColourGradient (kBack.brighter (0.08f), b.getCentreX(), 0.0f, kBack.darker (0.4f), b.getCentreX(), b.getBottom(), false));
                g.fillRect (b);
                draw (g);
            }
            for (const auto& c : caps) if (c.page == -1 || shows (c.page)) caption (g, c.text, c.r, c.dim ? (hw ? kInkDim : kTextDim) : kInk, c.j);
            grimoire::credit (g, juce::Rectangle<float> (20.0f, (float) getHeight() - 28.0f, (float) getWidth() - 40.0f, 18.0f), hw ? col (0xff6b7580) : (dark ? sk::slate::dim : col (0xff8a8272)), juce::Justification::centred);
        }

        // ---- THE 3D LOOK (opt-in per window; on wherever a window has it, no menu item). Call enable3D() last in the window's constructor,
        // with the plugin's own juce_add_binary_data getter (e.g. AnvilAssets::getNamedResource) and the plugin's name as its tag.
        // Plates are plate_<light|dark>_<base|lit|sheen>[_p<page>].<jpg|png> (MAIN has no _p); a page without plates stays drawn.
        struct Plates { juce::Image base, lit, sheen; bool tried = false; };
        struct PlateStore { Plates light[10], dark[10]; };                                // shared by the plugin's open windows
        void enable3D (std::function<const char* (const char*, int&)> getResource, const juce::String& tag)
        {
            plateRes = std::move (getResource); plateTag = tag;
            plateStore = std::make_unique<juce::SharedResourcePointer<PlateStore>>();
            markPlated();
            set3D (threeD);
        }
        bool has3D() const { return (bool) plateRes; }
        bool show3D() { return has3D() && threeD && ! hw && plateFits() && plates (page).base.isValid(); }
        // a console whose page changes shape (a part that comes and goes, moves or grows) keeps that part flat: call before enable3D.
        // plateFits() false (a console's own override) shows the flat look for now, e.g. while a screen fills the window
        void keepFlat (juce::Component& c) { flatOnes.push_back (&c); }
        virtual bool plateFits() const { return true; }
        const Plates& plates (int pg)
        {
            static const Plates none;
            if (plateStore == nullptr || ! juce::isPositiveAndBelow (pg, 10)) return none;
            auto& p = (dark ? (*plateStore)->dark : (*plateStore)->light)[(size_t) pg];
            if (! p.tried)
            {
                p.tried = true;
                auto img = [&] (const char* kind, const char* ext)
                {
                    const juce::String nm = juce::String ("plate_") + (dark ? "dark_" : "light_") + kind + (pg > 0 ? "_p" + juce::String (pg) : juce::String()) + "_" + ext;
                    int n = 0;
                    if (const char* d = plateRes (nm.toRawUTF8(), n)) return juce::ImageFileFormat::loadFrom (d, (size_t) n);
                    return juce::Image();
                };
                p.base = img ("base", "jpg"); p.lit = img ("lit", "jpg"); p.sheen = img ("sheen", "png");
            }
            return p;
        }
        // opt-in: the tabs' plates hold only the part that differs from page bandPage's: a band of the window from bandTop down (as tall as the picture);
        // the rest is drawn from bandPage's plate, so a window with many tabs stays small on disk and in memory (Chisel)
        int bandPage = -1; float bandTop = 0.0f;
        bool banded (int pg) const { return bandPage >= 0 && pg != bandPage && isTab (pg); }
        void drawPlate (juce::Graphics& g, juce::Image Plates::* kind, int pg, float w, float h)
        {
            const auto& img = plates (pg).*kind;
            if (! banded (pg)) { g.drawImage (img, { 0.0f, 0.0f, w, h }); return; }
            const float top = std::round (bandTop / (float) getHeight() * h), tall = std::round ((float) img.getHeight() * w / (float) juce::jmax (1, img.getWidth()));
            { juce::Graphics::ScopedSaveState ss (g); g.excludeClipRegion (juce::Rectangle<float> (0.0f, top, w, tall).toNearestInt()); g.drawImage (plates (bandPage).*kind, { 0.0f, 0.0f, w, h }); }
            g.drawImage (img, { 0.0f, top, w, tall });
        }
        void set3D (bool on)
        {
            threeD = on;
            helpButton.setAlpha (show3D() ? 0.0f : 1.0f);                             // the plate has the help key (it still takes the click)
            plateCache = {}; sheenCache = {};
            repaint();
        }
        // which parts are on the plates: every key, dial, screen and fader of the window itself (not in a popover), except a key that is
        // drawn as part of a screen or sits on a screen's glass, a dial drawn as a fader, and the licence key (it goes once the key is in)
        void markPlated()
        {
            auto pg = [this] (const juce::Component* c) { for (const auto& e : pageOf) if (e.c == c) return e.page; return -1; };
            auto onGlass = [&] (const juce::Component* c)
            {
                for (auto& x : screens) if (x->getParentComponent() == this && pg (x.get()) == pg (c) && x->getBounds().expanded (1).contains (c->getBounds())) return true;
                return false;
            };
            for (auto& k : keys) k->plated = k->getParentComponent() == this && ! k->screenStyle && ! onGlass (k.get());
            for (auto* k : { &prevKey, &nextKey, &randKey, &pageKey1, &pageKey2, &binKey, &skinKey, &bypassKey, &undoKey, &redoKey, &abKey[0], &abKey[1] }) k->plated = k->getParentComponent() == this;
            for (auto& d : dials) d->plated = d->getParentComponent() == this && ! d->fader;
            for (auto& x : screens) x->plated = x->getParentComponent() == this;
            for (auto* x : { &brand, &presetScreen }) x->plated = true;
            for (auto& f : faders) f->plated = f->getParentComponent() == this;
            for (auto* c : flatOnes)                                                    // parts that come and go or move: drawn flat over the plate
            {
                if (auto* k = dynamic_cast<Key*> (c)) k->plated = false;
                if (auto* d = dynamic_cast<Dial*> (c)) d->plated = false;
                if (auto* x = dynamic_cast<Screen*> (c)) x->plated = false;
                if (auto* f = dynamic_cast<Fader*> (c)) f->plated = false;
            }
        }
        // for the screenshot tool (SK_LAYOUT=<file>): the plated parts of the page on show as JSON, which console_scene.py models
        void dumpLayout (const juce::File& f)
        {
            auto rect = [] (juce::Rectangle<float> r) { juce::Array<juce::var> a; a.add (r.getX()); a.add (r.getY()); a.add (r.getWidth()); a.add (r.getHeight()); return juce::var (a); };
            auto obj = [] { return juce::var (new juce::DynamicObject()); };
            auto shown = [this] (const juce::Component& c) { return c.isVisible() && c.getParentComponent() == this; };
            juce::var root = obj(); auto* rd = root.getDynamicObject();
            rd->setProperty ("page", page); rd->setProperty ("w", getWidth()); rd->setProperty ("h", getHeight()); rd->setProperty ("dark", dark);
            rd->setProperty ("plugin", proc.getName()); rd->setProperty ("klit", (int) (kLit.getARGB() & 0xffffff));
            juce::Array<juce::var> pan, ks, ds, ss, fs;
            for (const auto& p : panels) if (p.page == -1 || shows (p.page)) { auto o = obj(); o.getDynamicObject()->setProperty ("r", rect (p.r)); o.getDynamicObject()->setProperty ("well", p.isWell); pan.add (o); }
            auto addKey = [&] (const Key& k)
            {
                if (! k.plated || ! shown (k)) return;
                auto o = obj(); auto* d = o.getDynamicObject();
                d->setProperty ("r", rect (k.getBounds().toFloat())); d->setProperty ("t", k.text); d->setProperty ("font", k.font);
                d->setProperty ("lit", (int) (k.lit.getARGB() & 0xffffff)); d->setProperty ("own", k.lit.getARGB() != 0); ks.add (o);
            };
            for (auto* k : { &prevKey, &nextKey, &randKey, &pageKey1, &pageKey2, &binKey, &skinKey, &bypassKey, &undoKey, &redoKey, &abKey[0], &abKey[1] }) if (k->getParentComponent() == this) addKey (*k);
            for (auto& k : keys) addKey (*k);
            for (auto& dl : dials) if (dl->plated && shown (*dl)) { auto o = obj(); o.getDynamicObject()->setProperty ("r", rect (dl->getBounds().toFloat())); ds.add (o); }
            for (auto* x : { &brand, &presetScreen }) { auto o = obj(); o.getDynamicObject()->setProperty ("r", rect (x->getBounds().toFloat())); ss.add (o); }
            for (auto& x : screens) if (x->plated && shown (*x)) { auto o = obj(); o.getDynamicObject()->setProperty ("r", rect (x->getBounds().toFloat())); ss.add (o); }
            for (auto& fd : faders) if (fd->plated && shown (*fd))
            {
                auto o = obj(); auto* d = o.getDynamicObject();
                d->setProperty ("r", rect (fd->getBounds().toFloat()));
                d->setProperty ("track", rect (fd->trackRect() + fd->getPosition().toFloat())); d->setProperty ("pill", rect (fd->pillRect() + fd->getPosition().toFloat()));
                fs.add (o);
            }
            rd->setProperty ("panels", pan); rd->setProperty ("keys", ks); rd->setProperty ("dials", ds); rd->setProperty ("screens", ss); rd->setProperty ("faders", fs);
            rd->setProperty ("help", rect (helpButton.getBounds().toFloat()));
            f.replaceWithText (juce::JSON::toString (root));
        }
        void paintOverChildren (juce::Graphics& g) override
        {
            if (! show3D()) return;
            const auto& sh = plates (page).sheen;                                      // the glass over the screens catches the light
            if (! sh.isValid()) return;
            const auto b = getLocalBounds().toFloat();
            const float sc = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
            const int pw = (int) std::ceil (b.getWidth() * sc), ph = (int) std::ceil (b.getHeight() * sc);
            if (! sheenCache.isValid() || sheenCache.getWidth() != pw || sheenCachePage != page || sheenCacheDark != dark)
            {
                sheenCache = juce::Image (juce::Image::ARGB, pw, ph, true); sheenCachePage = page; sheenCacheDark = dark;
                juce::Graphics ig (sheenCache); ig.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                drawPlate (ig, &Plates::sheen, page, (float) pw, (float) ph);
            }
            g.setOpacity (1.0f); g.drawImage (sheenCache, b);
        }

    protected:
        sk::SkProcessorBase& proc;
        sk::slate::MenuStyled<sk::ui::LookAndFeel> lnf;
        std::vector<std::unique_ptr<Key>> keys;
        std::vector<std::unique_ptr<Dial>> dials;
        std::vector<std::unique_ptr<Screen>> screens;
        std::vector<std::unique_ptr<GlassHit>> glassHits; std::vector<GlassCell> glassCells; std::vector<std::unique_ptr<Fader>> faders; const Screen* currentGlass = nullptr;   // the path pad (opt-in)
        // popover layer (see popPanel)
        sk::pop::Layer popLayer;
        std::vector<sk::pop::Panel*> popPanels;
        std::vector<std::pair<Key*, int>> popCycles;
        Key randKey;
        Key undoKey, redoKey;                                                             // opt-in: undoKeys()
        Key abKey[2]; std::unique_ptr<sk::ABSlots> ab;                                    // opt-in: abKeys()
        struct Watch : public juce::MouseListener
        {
            explicit Watch (Console& c) : owner (c) {}
            void mouseDown (const juce::MouseEvent& e) override { if (e.eventComponent != &owner.undoKey && e.eventComponent != &owner.redoKey && e.eventComponent != &owner.abKey[0] && e.eventComponent != &owner.abKey[1]) owner.touchTicks = 45; }
            void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override { owner.touchTicks = 45; }
            Console& owner;
        } watch { *this };
        bool undoOn = false, changing = false; int touchTicks = 0, stillTicks = 0;
        std::vector<bool> undone; std::vector<float> seen;
        std::unique_ptr<sk::band::Watch> bandWatch; std::unique_ptr<sk::band::Slider> bandSlider; std::unique_ptr<sk::band::TimeSlider> bandTime; juce::String bandName;
        std::vector<std::pair<Key*, int>> rndChoices;
        sk::rnd::Session randSession;
        Screen brand, presetScreen;
        Key prevKey, nextKey, bypassKey, skinKey, licenceKey, pageKey1, pageKey2, thirdKey, binKey;
        sk::help::TooltipWindow tooltips { this, 650 };
        sk::help::Button helpButton;

        // DARK: the prompt line of a status screen (the cursor goes after it); returns the x where the cursor goes
        float promptLine (juce::Graphics& g, juce::Rectangle<float> line, juce::Font f)
        {
            float cx = line.getX();
            if (dark)
            {
                const juce::String w = sk::slate::haunt().prompt();
                if (w.isNotEmpty())
                {
                    const juce::String t = ">> " + sk::slate::corrupt (w, 7); g.setColour (kText); g.setFont (f);
                    g.drawText (t, line, juce::Justification::centredLeft, true);
                    cx += f.getStringWidthFloat (t) + 3.0f;
                }
            }
            return cx;
        }
        // DARK: an eye in a screen, looking away from the mouse
        void eyeIn (juce::Graphics& g, Screen& scr, juce::Point<float> ec, float w)
        {
            if (! dark) return;
            juce::Point<float> look (std::sin ((float) sk::slate::haunt().age() * 0.35f) * 0.3f, 0.0f);
            const auto m = scr.getMouseXYRelative().toFloat() - juce::Point<float> (1.5f, 1.5f);
            if (scr.getLocalBounds().expanded (30).contains (m.toInt()))
            {
                const auto d = m - ec; const float len = std::max (1.0f, std::sqrt (d.x * d.x + d.y * d.y));
                look = { -d.x / len, -d.y / len };
            }
            sk::slate::eye (g, ec, w, sk::slate::haunt().eyeOpen(), look);
        }
        int blink = 0;

    private:
        void timerCallback() override
        {
            if (! startPageDone) { startPageDone = true; if (const char* e = std::getenv ("SK_START_PAGE")) setPage (std::atoi (e)); if (std::getenv ("SK_DARK") != nullptr) skinKey.onClick(); if (const char* e = std::getenv ("SK_POP")) openPop (std::atoi (e));     // for the screenshot tool: open on the extras page
                                   if (has3D()) { if (const char* e3 = std::getenv ("SK_3D")) set3D (std::atoi (e3) != 0); if (const char* lp = std::getenv ("SK_LAYOUT")) dumpLayout (juce::File (juce::String (lp))); } }   // the 3D look: on or off, and the page's layout for console_scene.py
            blink = (blink + 1) % 30;
            tick();
            if (undoOn) { historyTick(); undoKey.refresh(); redoKey.refresh(); }
            for (auto& c : popCycles)
            {
                const auto& pi = proc.info (c.second); const int i = juce::roundToInt (proc.getParam (c.second));
                const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
                if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
            }
            for (auto& k : keys) k->refresh();
            for (auto* k : { &prevKey, &nextKey, &bypassKey, &skinKey, &licenceKey, &pageKey1, &pageKey2, &thirdKey, &binKey }) k->refresh();
            if (licenceKey.isVisible() && proc.licensed.load()) licenceKey.setVisible (false);
            for (auto& d : dials) d->refresh();
            for (auto& f : faders) f->refresh();
            for (auto& s : screens) s->repaint();
            presetScreen.repaint();
            if (dark)
            {
                float lv = 0.0f; bool clip = false; levels (lv, clip);
                sk::slate::haunt().tick (lv, clip);
                if ((++hauntTick & 1) == 0) repaint();
            }
        }
        struct Panel { juce::Rectangle<float> r; bool isWell; int page; };
        struct Cap { juce::String text; juce::Rectangle<float> r; bool dim; juce::Justification j; int page; };
        std::vector<Panel> panels;
        std::vector<Cap> caps;
        juce::String name, sub;
        juce::Image panelCache; double panelCacheAt = 0.0; int hauntTick = 0;
        struct PageComp { juce::Component* c; int page; };
        std::vector<PageComp> pageOf; int building = 0, page = 0; bool startPageDone = false;
        PathSetup pathSetup; std::unique_ptr<juce::Component> pathPick;
        std::vector<juce::Component*> flatOnes;                                             // keepFlat
        std::function<const char* (const char*, int&)> plateRes; juce::String plateTag;        // the 3D look (enable3D)
        std::unique_ptr<juce::SharedResourcePointer<PlateStore>> plateStore;
        juce::Image plateCache, sheenCache; int plateCachePage = -1, sheenCachePage = -1; bool plateCacheDark = false, sheenCacheDark = false;
    };

    // ---- the 3D look's helpers for the widgets (declared at the top)
    inline bool plated3D (const juce::Component& c)
    {
        if (! threeD) return false;
        auto* con = dynamic_cast<Console*> (c.getParentComponent());
        return con != nullptr && con->show3D();
    }
    inline void drawLitPlate (juce::Graphics& g, const juce::Component& c, juce::Rectangle<float> clip, juce::Point<float> shift)
    {
        auto* con = dynamic_cast<Console*> (c.getParentComponent());
        if (con == nullptr) return;
        const int pg = con->getPage(); const bool band = con->banded (pg);
        const bool inBand = band && (float) c.getY() + shift.y >= con->bandTop;                                       // which picture holds it
        const auto& img = con->plates (band && ! inBand ? con->bandPage : pg).lit; if (inBand) shift.y -= con->bandTop;
        if (! img.isValid()) return;
        const auto at = c.getPosition().toFloat() + shift;                          // where c's top left sits on the plate
        const float k = (float) con->getWidth() / (float) img.getWidth();          // window px per plate px
        const auto src = ((clip + at) / k).getSmallestIntegerContainer().getIntersection (img.getBounds());
        if (src.isEmpty()) return;
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (clip.getSmallestIntegerContainer());
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (1.0f);                                                       // an image takes the current colour's alpha
        g.drawImage (img.getClippedImage (src), src.toFloat() * k - at);
    }
}
