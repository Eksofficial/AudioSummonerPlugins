#include "PestilenceEditor.h"
#include <cmath>

using namespace pst;
using namespace pst::ui;

namespace
{
    // Bile: a sickly yellow-green, kin to Beastiary's moss green but its own
    const juce::Colour kAccent (0xffaab43a), kAccentHi (0xffcbd35e), kSecond (0xffc9bf8e), kGlow (0xff1d1c0a);
    const juce::Colour kBone (0xffd9c9a4);   // Kind B, beside the accent's Kind A

    void pestilencePalette()
    {
        // Classic (kit plugins open in Grimoire; kept for completeness): soot, bone and bile
        skc::classic() = { juce::Colour (0xff12130c), juce::Colour (0xff1a1b12), juce::Colour (0xff1d1f13), juce::Colour (0xff353824),
                           juce::Colour (0xff474a30), juce::Colour (0xffe3e0cc), juce::Colour (0xff9a977a), kAccent,
                           juce::Colour (0xffa9ac86), juce::Colour (0xffc0583a), juce::Colour (0xff3e4022), juce::Colour (0xfffff3b0),
                           kAccentHi, juce::Colour (0xff1a1b12), juce::Colour (0xff42431f) };
        skc::grimoireAccent() = { kAccent, kAccentHi, kSecond, kGlow };
    }

    juce::Colour colA() { return skc::brass; }
    juce::Colour colB() { return kBone; }

    juce::Font capFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.18f); }

    juce::String noteName (int m)
    {
        static const char* const n[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        return juce::String (n[((m % 12) + 12) % 12]) + juce::String (m / 12 - 2);   // C3 = 60, so note 36 is C1
    }

    int choiceOf (const sk::SkProcessorBase& p, int param) { return (int) std::lround (p.getParam (param)); }

    // A small drawing of each creature, seen from above, head up, in a box of side 1 (scaled into r)
    void drawKind (juce::Graphics& g, int kind, juce::Rectangle<float> r, juce::Colour col)
    {
        const float s = juce::jmin (r.getWidth(), r.getHeight());
        const float x0 = r.getCentreX() - s * 0.5f, y0 = r.getCentreY() - s * 0.5f;
        auto P = [&] (float x, float y) { return juce::Point<float> (x0 + x * s, y0 + y * s); };
        auto ell = [&] (float cx, float cy, float w, float h) { const auto p = P (cx - w * 0.5f, cy - h * 0.5f); g.fillEllipse (p.x, p.y, w * s, h * s); };
        auto ln = [&] (float ax, float ay, float bx, float by, float t) { g.drawLine ({ P (ax, ay), P (bx, by) }, t * s); };
        g.setColour (col);
        switch (kind)
        {
            case kRats:
            {
                ell (0.5f, 0.52f, 0.30f, 0.46f);
                ell (0.5f, 0.24f, 0.18f, 0.22f);
                ell (0.40f, 0.18f, 0.08f, 0.08f); ell (0.60f, 0.18f, 0.08f, 0.08f);
                juce::Path t; t.startNewSubPath (P (0.5f, 0.74f)); t.cubicTo (P (0.52f, 0.88f), P (0.72f, 0.86f), P (0.78f, 0.96f));
                g.strokePath (t, juce::PathStrokeType (0.035f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                break;
            }
            case kFlies:
            {
                g.setColour (col.withAlpha (col.getFloatAlpha() * 0.45f));
                ell (0.32f, 0.42f, 0.30f, 0.20f); ell (0.68f, 0.42f, 0.30f, 0.20f);
                g.setColour (col);
                ell (0.5f, 0.52f, 0.18f, 0.36f);
                ell (0.5f, 0.30f, 0.20f, 0.14f);
                break;
            }
            case kLocusts:
            {
                g.setColour (col.withAlpha (col.getFloatAlpha() * 0.45f));
                juce::Path w; w.addTriangle (P (0.5f, 0.32f), P (0.32f, 0.92f), P (0.68f, 0.92f)); g.fillPath (w);
                g.setColour (col);
                ell (0.5f, 0.56f, 0.13f, 0.62f);
                ell (0.5f, 0.20f, 0.14f, 0.14f);
                ln (0.44f, 0.52f, 0.20f, 0.36f, 0.03f); ln (0.20f, 0.36f, 0.16f, 0.78f, 0.03f);
                ln (0.56f, 0.52f, 0.80f, 0.36f, 0.03f); ln (0.80f, 0.36f, 0.84f, 0.78f, 0.03f);
                ln (0.47f, 0.14f, 0.36f, 0.04f, 0.02f); ln (0.53f, 0.14f, 0.64f, 0.04f, 0.02f);
                break;
            }
            case kBeetles:
            {
                ell (0.5f, 0.56f, 0.46f, 0.56f);
                ell (0.5f, 0.24f, 0.22f, 0.16f);
                g.setColour (skc::bg); ln (0.5f, 0.32f, 0.5f, 0.82f, 0.025f);
                g.setColour (col);
                for (int i = 0; i < 3; ++i)
                {
                    const float y = 0.42f + 0.13f * (float) i;
                    ln (0.28f, y, 0.12f, y - 0.05f + 0.05f * (float) i, 0.025f); ln (0.72f, y, 0.88f, y - 0.05f + 0.05f * (float) i, 0.025f);
                }
                break;
            }
            case kSpiders:
            {
                ell (0.5f, 0.58f, 0.24f, 0.28f);
                ell (0.5f, 0.38f, 0.16f, 0.16f);
                for (int i = 0; i < 4; ++i)
                {
                    const float y = 0.32f + 0.07f * (float) i, k = (float) i - 1.5f;
                    ln (0.45f, y, 0.22f, y - 0.10f + 0.04f * k, 0.022f); ln (0.22f, y - 0.10f + 0.04f * k, 0.08f, y + 0.08f * k, 0.022f);
                    ln (0.55f, y, 0.78f, y - 0.10f + 0.04f * k, 0.022f); ln (0.78f, y - 0.10f + 0.04f * k, 0.92f, y + 0.08f * k, 0.022f);
                }
                break;
            }
            case kBats:
            {
                juce::Path w;
                w.startNewSubPath (P (0.5f, 0.36f));
                w.lineTo (P (0.30f, 0.30f)); w.lineTo (P (0.06f, 0.40f)); w.lineTo (P (0.16f, 0.50f)); w.lineTo (P (0.26f, 0.48f));
                w.lineTo (P (0.34f, 0.60f)); w.lineTo (P (0.5f, 0.66f));
                w.lineTo (P (0.66f, 0.60f)); w.lineTo (P (0.74f, 0.48f)); w.lineTo (P (0.84f, 0.50f)); w.lineTo (P (0.94f, 0.40f));
                w.lineTo (P (0.70f, 0.30f)); w.closeSubPath();
                g.fillPath (w);
                ell (0.5f, 0.36f, 0.12f, 0.14f);
                juce::Path e; e.addTriangle (P (0.45f, 0.32f), P (0.47f, 0.22f), P (0.49f, 0.31f)); e.addTriangle (P (0.51f, 0.31f), P (0.53f, 0.22f), P (0.55f, 0.32f));
                g.fillPath (e);
                break;
            }
            case kMaggots:
            {
                for (int i = 0; i < 7; ++i)
                {
                    const float t = (float) i / 6.0f, a = -1.2f + 2.4f * t;
                    const float x = 0.5f + 0.28f * std::sin (a), y = 0.16f + 0.7f * t, w = 0.17f - 0.07f * std::abs (t - 0.35f);
                    ell (x, y, w, w * 0.9f);
                }
                break;
            }
            case kMoths:
            {
                g.setColour (col.withAlpha (col.getFloatAlpha() * 0.55f));
                juce::Path w;
                w.addTriangle (P (0.5f, 0.34f), P (0.06f, 0.30f), P (0.20f, 0.66f));
                w.addTriangle (P (0.5f, 0.34f), P (0.94f, 0.30f), P (0.80f, 0.66f));
                w.addTriangle (P (0.5f, 0.50f), P (0.24f, 0.66f), P (0.40f, 0.82f));
                w.addTriangle (P (0.5f, 0.50f), P (0.76f, 0.66f), P (0.60f, 0.82f));
                g.fillPath (w);
                g.setColour (col);
                ell (0.5f, 0.52f, 0.11f, 0.42f);
                ln (0.48f, 0.32f, 0.36f, 0.16f, 0.02f); ln (0.52f, 0.32f, 0.64f, 0.16f, 0.02f);
                break;
            }
            default: break;
        }
    }

    //==========================================================================
    // A caption on the plate (KIND A, BEHAVIOUR ...), with an optional live value after it; it does not take clicks.
    class Caption : public juce::Component
    {
    public:
        Caption (const juce::String& t, std::function<juce::String()> v = {}, std::function<juce::Colour()> vc = {})
            : text (t), value (std::move (v)), valueColour (std::move (vc)) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            const auto f = capFont();
            g.setColour (skc::brass);
            g.setFont (f);
            g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
            if (! value) return;
            shown = value();
            const int x = (int) std::ceil (juce::GlyphArrangement::getStringWidth (f, text)) + 10;
            g.setColour (valueColour ? valueColour() : skc::text);
            g.setFont (grimoire::on() ? grimoire::display (13.5f) : skc::sans (10.5f));
            g.drawFittedText (shown, x, 0, getWidth() - x, getHeight(), juce::Justification::centredLeft, 1, 0.8f);
        }
        void refresh() { if (value && value() != shown) repaint(); }
    private:
        juce::String text, shown;
        std::function<juce::String()> value;
        std::function<juce::Colour()> valueColour;
    };

    // The eight kinds of creature as small drawings, four by two; the chosen one lit in its colour.
    class KindPicker : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        KindPicker (sk::SkProcessorBase& p, int prm, std::function<juce::Colour()> c, std::function<bool()> d)
            : proc (p), param (prm), colour (std::move (c)), dim (std::move (d))
        {
            setTooltip (p.paramHelp (prm));
        }

        void paint (juce::Graphics& g) override
        {
            const int sel = choiceOf (proc, param);
            const bool isDim = dim && dim();
            const auto col = colour();
            for (int k = 0; k < kNumKinds; ++k)
            {
                const auto r = cell (k).toFloat().reduced (2.0f);
                const bool on = k == sel, over = k == hover;
                g.setColour (on ? col.withAlpha (isDim ? 0.08f : 0.16f) : skc::bg.withAlpha (over ? 0.75f : 0.5f));
                g.fillRoundedRectangle (r, 4.0f);
                g.setColour (on ? col.withAlpha (isDim ? 0.5f : 1.0f) : (over ? skc::dim : skc::border));
                g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, on ? 1.4f : 1.0f);
                const auto ic = on ? col.withAlpha (isDim ? 0.55f : 1.0f) : skc::dim.withAlpha (over ? 0.95f : 0.7f);
                drawKind (g, k, r.reduced (5.0f, 3.0f), ic);
            }
            lastSel = sel; lastDim = isDim;
        }

        void refresh() { if (choiceOf (proc, param) != lastSel || ((bool) dim && dim() != lastDim)) repaint(); }

        void mouseMove (const juce::MouseEvent& e) override { setHover (indexAt (e.getPosition())); }
        void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const int k = indexAt (e.getPosition());
            if (k >= 0) proc.setParamFromUi (param, (float) k);
            repaint();
        }

    private:
        juce::Rectangle<int> cell (int k) const
        {
            const int w = getWidth() / 4, h = getHeight() / 2;
            return { (k % 4) * w, (k / 4) * h, w, h };
        }
        int indexAt (juce::Point<int> p) const
        {
            for (int k = 0; k < kNumKinds; ++k) if (cell (k).contains (p)) return k;
            return -1;
        }
        void setHover (int k)
        {
            if (k == hover) return;
            hover = k;
            setTooltip (k >= 0 ? juce::String (kindInfo (k).name) + ": " + kindInfo (k).how : proc.paramHelp (param));
            repaint();
        }

        sk::SkProcessorBase& proc;
        int param, hover = -1, lastSel = -1;
        bool lastDim = false;
        std::function<juce::Colour()> colour;
        std::function<bool()> dim;
    };

    // One of the four actions, a pad: its name and its MIDI note; lit while it runs, the light draining as it ends.
    class ActionPad : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        ActionPad (const juce::String& n, int noteNum, std::function<float()> runningFn, std::function<void()> fire)
            : name (n), note (noteNum), running (std::move (runningFn)), onFire (std::move (fire)) {}

        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced (1.5f);
            const float run = juce::jlimit (0.0f, 1.0f, running());
            const bool over = isMouseOver();
            g.setColour (skc::bg.withAlpha (0.6f));
            g.fillRoundedRectangle (r, 4.0f);
            if (held || run > 0.0f)
            {
                g.setColour (skc::brass.withAlpha (0.18f + 0.22f * (held ? 1.0f : run)));
                g.fillRoundedRectangle (r.withWidth (juce::jmax (8.0f, r.getWidth() * (held ? 1.0f : run))), 4.0f);
            }
            g.setColour (run > 0.0f || held ? skc::brass : (over ? skc::brass.withAlpha (0.8f) : skc::brass.withAlpha (0.45f)));
            g.drawRoundedRectangle (r, 4.0f, run > 0.0f ? 1.5f : 1.0f);
            const int mid = getHeight() / 2;
            g.setColour (skc::text);
            g.setFont (grimoire::on() ? grimoire::display (13.0f) : skc::sans (11.0f, true));
            g.drawFittedText (name, 4, mid - 16, getWidth() - 8, 16, juce::Justification::centredBottom, 1, 0.8f);
            g.setColour (skc::dim);
            g.setFont (skc::sans (9.5f));
            g.drawText ("note " + juce::String (note) + ", " + noteName (note), 2, mid + 1, getWidth() - 4, 12, juce::Justification::centredTop, false);
            last = run;
        }
        void refresh() { if (std::abs (running() - last) > 0.005f) repaint(); }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDown (const juce::MouseEvent&) override { held = true; if (onFire) onFire(); repaint(); }
        void mouseUp (const juce::MouseEvent&) override { held = false; repaint(); }

    private:
        juce::String name;
        int note;
        std::function<float()> running;
        std::function<void()> onFire;
        bool held = false;
        float last = -1.0f;
    };

    // The gear in the plate's corner (Beastiary's).
    class Gear : public juce::Button
    {
    public:
        Gear() : juce::Button ("Settings") { setTooltip ("Headphones (binaural), LFE send, how MIDI plays the swarm, and the card effects."); }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto c = getLocalBounds().toFloat().getCentre();
            g.setColour (down ? skc::text : (over ? skc::text.withAlpha (0.9f) : skc::brass));
            for (int i = 0; i < 8; ++i)
            {
                const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi;
                g.drawLine (c.x + 6.0f * std::sin (a), c.y - 6.0f * std::cos (a), c.x + 9.0f * std::sin (a), c.y - 9.0f * std::cos (a), 2.4f);
            }
            g.drawEllipse (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f, 1.6f);
            g.drawEllipse (c.x - 2.5f, c.y - 2.5f, 5.0f, 5.0f, 1.2f);
        }
    };

    //==========================================================================
    // One card's controls under its picture: a dial, then stacked rows (or anything else of a row's height), an optional note.
    class CardBody : public juce::Component
    {
    public:
        static constexpr int knobH = 78, rowH = 27, adv = 30;

        CardBody (sk::SkProcessorBase& p, int dialParam, const juce::String& dialLabel = {})
        {
            knob = std::make_unique<sk::ui::Knob> (p, dialParam, dialLabel);
            addAndMakeVisible (*knob);
        }
        template <class C> C* add (std::unique_ptr<C> c)
        {
            auto* raw = c.get();
            if (auto* r = dynamic_cast<sk::ui::Row*> (static_cast<juce::Component*> (raw))) r->setStacked (true);
            addAndMakeVisible (*raw);
            items.push_back (std::unique_ptr<juce::Component> (c.release()));
            return raw;
        }
        void setNote (const juce::String& t) { note = std::make_unique<sk::ui::Note> (t); addAndMakeVisible (*note); }
        int heightNeeded (int w) const
        {
            int h = knobH + (int) items.size() * adv;
            if (note != nullptr) h += note->heightFor (w) + 2;
            return h;
        }
        void resized() override
        {
            knob->setBounds (0, 0, getWidth(), knobH);
            int y = knobH;
            for (auto& c : items) { c->setBounds (0, y, getWidth(), rowH); y += adv; }
            if (note != nullptr) note->setBounds (0, y + 2, getWidth(), juce::jmax (0, juce::jmin (note->heightFor (getWidth()), getHeight() - y - 2)));
        }
    private:
        std::unique_ptr<sk::ui::Knob> knob;
        std::vector<std::unique_ptr<juce::Component>> items;
        std::unique_ptr<sk::ui::Note> note;
    };

    // A small label over a choice grid inside a card (Surface), in the rows' own label font.
    class SmallLabel : public juce::Component
    {
    public:
        explicit SmallLabel (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            g.setFont (skc::sans (11.5f));
            g.setColour (skc::dim);
            g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, true);
        }
    private:
        juce::String text;
    };

    // The limiter, laid out like a row: its name, the gain it takes off, a bar from the right.
    class LimiterRow : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit LimiterRow (std::function<float()> grFn) : gr (std::move (grFn))
        {
            setTooltip ("The peak limiter at the output keeps the swarm under 0 dBFS. This is how much it takes off now; it is meant to touch only the loudest bursts.");
        }
        static float dbOf (float lin) { return lin > 0.0f && lin < 1.0f ? juce::jmax (-24.0f, 20.0f * std::log10 (lin)) : 0.0f; }
        void paint (juce::Graphics& g) override
        {
            const float db = dbOf (gr());
            g.setFont (skc::sans (11.5f));
            g.setColour (skc::dim);
            g.drawText ("Limiter", 0, 0, getWidth() - 60, 15, juce::Justification::centredLeft, true);
            g.setFont (skc::sans (11.5f, true));
            g.setColour (skc::text);
            g.drawText (juce::String (db, 1) + " dB", getWidth() - 60, 0, 60, 15, juce::Justification::centredRight, false);
            const auto bar = juce::Rectangle<float> (2.0f, 19.0f, (float) getWidth() - 4.0f, 5.0f);
            g.setColour (skc::bg.withAlpha (0.8f));
            g.fillRoundedRectangle (bar, 2.5f);
            g.setColour (skc::border);
            g.drawRoundedRectangle (bar, 2.5f, 1.0f);
            const float w = bar.getWidth() * juce::jlimit (0.0f, 1.0f, -db / 12.0f);
            if (w > 0.5f) { g.setColour (skc::rust); g.fillRoundedRectangle (bar.withLeft (bar.getRight() - w), 2.5f); }
            last = db;
        }
        void refresh() { if (std::abs (dbOf (gr()) - last) > 0.05f) repaint(); }
    private:
        std::function<float()> gr;
        float last = 1.0f;
    };

    // A note whose text changes (the export's file format follows the sample rate and Headphones).
    class LiveNote : public juce::Component
    {
    public:
        explicit LiveNote (std::function<juce::String()> t) : text (std::move (t)) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            shown = text();
            g.setColour (skc::dim);
            g.setFont (grimoire::on() ? grimoire::italic (12.5f) : skc::sans (10.5f));
            g.drawFittedText (shown, getLocalBounds().withTrimmedLeft (4), juce::Justification::topLeft, 8, 1.0f);
        }
        void refresh() { if (text() != shown) repaint(); }
    private:
        std::function<juce::String()> text;
        juce::String shown;
    };

    //==========================================================================
    // Drags a whole rendered set (a folder of WAV files) to the DAW; shows the render's progress. Right-click: save copies, show the files.
    class SetChip : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        SetChip()
        {
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            setTooltip ("Drag this onto your DAW or a folder: all the files of the set go together. Right-click to save copies or show the files.");
        }
        std::function<juce::File()> folder;          // the newest finished set (may not exist yet)
        std::function<bool()> busy, stale;
        std::function<float()> progress;
        std::function<void (const juce::File&)> onKept;   // a set went to the DAW or was saved: keep it

        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced (0.5f);
            const bool isBusy = busy && busy();
            const auto fs = files();
            const bool ready = ! fs.isEmpty();
            const bool old = ready && stale && stale();
            const bool hover = isMouseOver() || dragging;
            g.setColour (skc::bg.withAlpha (hover && ready ? 0.9f : 0.65f));
            g.fillRoundedRectangle (r, 4.0f);
            if (isBusy)
            {
                const float pr = progress ? juce::jlimit (0.0f, 1.0f, progress()) : 0.0f;
                g.setColour (skc::brass.withAlpha (0.22f));
                g.fillRoundedRectangle (r.withWidth (juce::jmax (8.0f, r.getWidth() * pr)), 4.0f);
            }
            g.setColour (ready ? (hover ? skc::brass : skc::brass.withAlpha (0.7f)) : skc::border);
            g.drawRoundedRectangle (r, 4.0f, 1.0f);

            // a small stack of sheets
            const float sx = r.getX() + 8.0f, sy = r.getCentreY() - 8.0f;
            for (int i = 2; i >= 0; --i)
            {
                const auto sh = juce::Rectangle<float> (sx + 3.0f * (float) i, sy + 3.0f * (float) (2 - i) - 2.0f, 10.0f, 13.0f);
                g.setColour (skc::panel); g.fillRect (sh);
                g.setColour ((ready ? skc::brass : skc::dim).withAlpha (ready ? 0.9f : 0.5f)); g.drawRect (sh, 1.0f);
            }

            juce::String t, s;
            if (isBusy) t = "Rendering " + juce::String (juce::roundToInt (100.0f * (progress ? progress() : 0.0f))) + " %";
            else if (! ready) t = "Not rendered yet";
            else { t = "Drag " + juce::String (fs.size()) + (fs.size() == 1 ? " file" : " files"); if (old) s = "older settings"; }
            const auto tr = getLocalBounds().withTrimmedLeft (32).withTrimmedRight (4);
            g.setColour (ready || isBusy ? skc::text : skc::dim);
            g.setFont (skc::sans (11.0f, ready));
            if (s.isEmpty()) g.drawFittedText (t, tr, juce::Justification::centredLeft, 1, 0.8f);
            else
            {
                g.drawFittedText (t, tr.withTrimmedBottom (getHeight() / 2), juce::Justification::bottomLeft, 1, 0.8f);
                g.setColour (skc::dim); g.setFont (skc::sans (9.5f));
                g.drawFittedText (s, tr.withTrimmedTop (getHeight() / 2 + 1), juce::Justification::topLeft, 1, 0.8f);
            }
        }

        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) showMenu(); }
        void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (dragging || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 5) return;
            const auto fs = files();
            if (fs.isEmpty()) return;
            juce::StringArray paths;
            for (const auto& f : fs) paths.add (f.getFullPathName());
            dragging = true;
            repaint();
            if (onKept) onKept (fs.getFirst().getParentDirectory());
            juce::DragAndDropContainer::performExternalDragDropOfFiles (paths, false, this,
                [safe = juce::Component::SafePointer<SetChip> (this)]
                {
                    if (safe != nullptr) { safe->dragging = false; safe->repaint(); }
                });
        }

    private:
        juce::Array<juce::File> files() const
        {
            juce::Array<juce::File> out;
            if (! folder) return out;
            const auto f = folder();
            if (! f.isDirectory()) return out;
            out = f.findChildFiles (juce::File::findFiles, false, "*.wav");
            out.sort();
            return out;
        }

        void showMenu()
        {
            juce::PopupMenu m;
            const bool ok = ! files().isEmpty();
            m.addItem (1, "Save copies to a folder...", ok);
            m.addItem (2, "Show the files", ok);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                [safe = juce::Component::SafePointer<SetChip> (this)] (int r)
                {
                    if (safe == nullptr || r == 0) return;
                    const auto fs = safe->files();
                    if (fs.isEmpty()) return;
                    if (r == 2) { fs.getFirst().revealToUser(); return; }
                    if (safe->onKept) safe->onKept (fs.getFirst().getParentDirectory());
                    safe->chooser = std::make_unique<juce::FileChooser> ("Choose a folder for the files", juce::File::getSpecialLocation (juce::File::userDesktopDirectory));
                    safe->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                        [fs] (const juce::FileChooser& fc)
                        {
                            const auto dest = fc.getResult();
                            if (dest == juce::File() || ! dest.isDirectory()) return;
                            for (const auto& f : fs) f.copyFileTo (dest.getChildFile (f.getFileName()));
                        });
                });
        }

        bool dragging = false;
        std::unique_ptr<juce::FileChooser> chooser;
    };

    //==========================================================================
    // The small pictures at the top of the cards, reading the settings (all deterministic: a fixed hash, no random state).
    float n01 (const sk::SkProcessorBase& p, int idx) { const auto& in = p.info (idx); return juce::jlimit (0.0f, 1.0f, (p.getParam (idx) - in.lo) / (in.hi - in.lo)); }
    float hsh (int i, float seed) { const float v = std::sin ((float) i * 12.9898f + seed) * 43758.5453f; return v - std::floor (v); }

    void drawArt (int which, juce::Graphics& g, juce::Rectangle<float> box, const sk::SkProcessorBase& p, const Dsp::View& v)
    {
        const float W = box.getWidth(), H = box.getHeight();
        const auto gold = skc::brass, dimGold = skc::brass.withAlpha (0.45f);
        switch (which)
        {
            case 0:   // the swarm: Kind A and Kind B mixed by Blend, as many dots as Count (on a log scale), as big as Size, placed by Seed
            {
                const float cnt = p.getParam (pCount), bl = n01 (p, pBlend), sz = n01 (p, pSize);
                const float seed = p.getParam (pSeed) * 0.37f;
                const int n = juce::jlimit (1, 90, juce::roundToInt (6.0f + 84.0f * std::log (juce::jmax (1.0f, cnt)) / std::log (400.0f)));
                for (int i = 0; i < n; ++i)
                {
                    const float x = 34.0f + hsh (i, 1.0f + seed) * (W - 68.0f), y = 5.0f + hsh (i, 7.0f + seed) * (H - 10.0f);
                    const bool isB = hsh (i, 3.0f + seed) < bl;
                    const float r = (0.8f + 1.6f * sz) * (0.7f + 0.6f * hsh (i, 5.0f));
                    g.setColour ((isB ? colB() : colA()).withAlpha (0.45f + 0.4f * hsh (i, 9.0f)));
                    g.fillEllipse (x - r, y - r, r * 2.0f, r * 2.0f);
                }
                drawKind (g, choiceOf (p, pKindA), { 3.0f, H * 0.5f - 14.0f, 28.0f, 28.0f }, colA());
                drawKind (g, choiceOf (p, pKindB), { W - 31.0f, H * 0.5f - 14.0f, 28.0f, 28.0f }, colB().withAlpha (0.25f + 0.75f * juce::jmin (1.0f, bl * 2.5f)));
                break;
            }
            case 1:   // the mood: Agitation = how jagged and tall the trails, Speed = how long they run
            {
                const float ag = n01 (p, pAgitation), sp = n01 (p, pSpeed);
                for (int t = 0; t < 4; ++t)
                {
                    juce::Path z;
                    const float y0 = 6.0f + (H - 12.0f) * ((float) t + 0.5f) / 4.0f;
                    const float len = (0.35f + 0.6f * sp) * (W - 16.0f);
                    const float x0 = 8.0f + (W - 16.0f - len) * hsh (t, 2.0f);
                    const int segs = 6 + juce::roundToInt (18.0f * ag);
                    for (int i = 0; i <= segs; ++i)
                    {
                        const float x = x0 + len * (float) i / (float) segs;
                        const float y = y0 + (hsh (i + 31 * t, 4.0f) - 0.5f) * (1.0f + 10.0f * ag);
                        if (i == 0) z.startNewSubPath (x, y); else z.lineTo (x, y);
                    }
                    g.setColour (gold.withAlpha (0.35f + 0.15f * (float) t));
                    g.strokePath (z, juce::PathStrokeType (1.2f));
                    g.fillEllipse (x0 + len - 2.0f, y0 - 2.0f, 4.0f, 4.0f);
                }
                break;
            }
            case 2:   // where: seen from the side, you at the left, the swarm at Distance, as wide as Spread, at Height; the floor in its Surface
            {
                const float floorY = H - 8.0f;
                const float dn = std::sqrt (n01 (p, pDistance)), spn = std::sqrt (n01 (p, pSpread)), hn = n01 (p, pHeight);
                const int surf = choiceOf (p, pSurface);
                g.setColour (dimGold);
                g.drawLine (4.0f, floorY, W - 4.0f, floorY, 1.0f);
                for (int i = 0; i < 24; ++i)   // the surface, under the floor line
                {
                    const float x = 6.0f + (W - 12.0f) * (float) i / 24.0f;
                    switch (surf)
                    {
                        case 0: if (i % 3 == 0) g.drawLine (x, floorY, x, floorY + 6.0f, 1.0f); break;                      // stone blocks
                        case 1: g.drawLine (x, floorY + 3.0f, x + 4.0f, floorY + 3.0f, 0.8f); break;                        // wood grain
                        case 2: g.fillEllipse (x + 2.0f * hsh (i, 1.0f), floorY + 1.5f + 3.5f * hsh (i, 2.0f), 1.5f, 1.5f); break;   // earth
                        case 3: g.drawLine (x, floorY + 1.0f, x + 3.0f, floorY + 5.5f, 1.0f); break;                        // leaves
                        case 4: g.drawLine (x, floorY + 1.0f, x + 4.0f, floorY + 6.0f, 0.7f); g.drawLine (x + 4.0f, floorY + 1.0f, x, floorY + 6.0f, 0.7f); break;   // metal
                        default: if (i % 2 == 0) g.drawEllipse (x, floorY + 2.0f, 3.5f, 2.5f, 0.8f); break;               // bone
                    }
                }
                // you: a head at ear height
                const float earY = floorY - 16.0f;
                g.setColour (skc::text);
                g.fillEllipse (10.0f, earY - 3.5f, 7.0f, 7.0f);
                const float cx = 26.0f + dn * (W - 54.0f), cy = floorY - 3.0f - hn * (H - 16.0f);
                const float half = 4.0f + spn * 22.0f;
                for (int i = 0; i < 26; ++i)
                {
                    const float x = cx + (hsh (i, 2.5f) - 0.5f) * 2.0f * half;
                    const float y = juce::jlimit (3.0f, floorY - 1.5f, cy + (hsh (i, 6.5f) - 0.5f) * 0.6f * half);
                    g.setColour (gold.withAlpha (0.5f + 0.4f * hsh (i, 8.0f)));
                    g.fillEllipse (x - 1.3f, y - 1.3f, 2.6f, 2.6f);
                }
                break;
            }
            case 3:   // the room: an arch, its echoes stronger with Room
            {
                const float rv = n01 (p, pRoom);
                auto arch = [&] (float cx, float baseY, float topY, float rx, juce::Colour col)
                {
                    juce::Path a;
                    a.startNewSubPath (cx - rx, baseY);
                    a.lineTo (cx - rx, topY);
                    a.addCentredArc (cx, topY, rx, rx, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, false);
                    a.lineTo (cx + rx, baseY);
                    g.setColour (col);
                    g.strokePath (a, juce::PathStrokeType (1.0f));
                };
                arch (36.0f, H - 2.0f, H - 22.0f, 16.0f, gold);
                arch (36.0f, H - 2.0f, H - 16.0f, 7.0f, dimGold);
                for (int i = 0; i < 4; ++i)
                {
                    const float er = 7.0f + 5.0f * (float) i;
                    const float al = (0.1f + 0.75f * rv) * (1.0f - 0.2f * (float) i);
                    arch (W - 40.0f, H - 2.0f, H - 10.0f, er, gold.withAlpha (juce::jlimit (0.0f, 1.0f, al)));
                }
                break;
            }
            case 9:   // the weight: a low swell under the swarm's scratches, deeper with Weight, fuller with Smash, sharper fronts with Punch
            {
                const float wt = n01 (p, pHeft), sm = n01 (p, pSmash), pu = n01 (p, pPunch);
                const float base = H - 3.0f;
                juce::Path swell;
                swell.startNewSubPath (4.0f, base);
                for (int i = 0; i <= 40; ++i)
                {
                    const float t = (float) i / 40.0f;
                    const float y = base - (H - 12.0f) * (0.2f + 0.5f * wt) * (0.55f + 0.45f * std::sin (t * 7.0f * juce::MathConstants<float>::pi)) * (0.6f + 0.4f * sm);
                    swell.lineTo (4.0f + (W - 8.0f) * t, y);
                }
                swell.lineTo (W - 4.0f, base);
                swell.closeSubPath();
                g.setColour (dimGold);
                g.fillPath (swell);
                g.setColour (gold);
                for (int i = 0; i < 9; ++i)
                {
                    const float x = 10.0f + (W - 20.0f) * ((float) i + 0.5f * hsh (i, 3.0f)) / 9.0f;
                    const float top = 4.0f + (H - 20.0f) * (1.0f - (0.35f + 0.65f * pu) * (0.5f + 0.5f * hsh (i, 5.0f)));
                    g.drawLine (x, base, x, top, 1.0f);
                }
                g.fillRect (4.0f, base, W - 8.0f, 1.0f);
                break;
            }
            case 4:   // what leaves: every speaker of the track, its level now (an unused one faint), the LFE in bone
            {
                const int fmt = juce::jlimit (0, 2, v.fmt);
                const int nch = fmt == 2 ? 8 : fmt == 1 ? 6 : 2;
                static const char* const spk[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
                const float cw = (W - 6.0f) / 8.0f, top = 4.0f, bot = H - 13.0f;
                g.setFont (skc::sans (8.5f));
                for (int ch = 0; ch < 8; ++ch)
                {
                    const bool used = ch < nch;
                    const float x = 3.0f + cw * (float) ch;
                    const auto slot = juce::Rectangle<float> (x + 3.0f, top, cw - 6.0f, bot - top);
                    g.setColour (skc::border.withAlpha (used ? 0.9f : 0.35f));
                    g.drawRoundedRectangle (slot, 1.5f, 1.0f);
                    if (used)
                    {
                        const float lv = juce::jlimit (0.0f, 1.0f, std::sqrt (v.peak[ch]));
                        g.setColour (ch == 3 ? colB() : gold);
                        g.fillRect (slot.reduced (1.5f).withTrimmedTop ((slot.getHeight() - 3.0f) * (1.0f - lv)));
                    }
                    g.setColour (used ? skc::dim : skc::dim.withAlpha (0.35f));
                    g.drawText (spk[ch], juce::Rectangle<float> (x - 3.0f, bot + 1.0f, cw + 6.0f, 11.0f), juce::Justification::centred, false);
                }
                break;
            }
            case 5:   // the loop: a ring of sound, its seam marked
            {
                const float ln = n01 (p, pLoopLen);
                const juce::Point<float> c (W * 0.5f, H * 0.5f);
                const float r0 = H * 0.32f;
                juce::Path w;
                const int n = 90;
                for (int i = 0; i <= n; ++i)
                {
                    const float a = (float) i / (float) n * juce::MathConstants<float>::twoPi;
                    const float r = r0 + 5.0f * (hsh (i % n, 3.0f) - 0.5f) * (0.6f + 0.4f * ln);
                    const auto q = juce::Point<float> (c.x + r * 1.9f * std::sin (a), c.y - r * std::cos (a));
                    if (i == 0) w.startNewSubPath (q); else w.lineTo (q);
                }
                g.setColour (gold.withAlpha (0.8f));
                g.strokePath (w, juce::PathStrokeType (1.0f));
                g.setColour (skc::text);
                g.drawLine (c.x, c.y - r0 - 6.0f, c.x, c.y - r0 + 6.0f, 1.4f);
                break;
            }
            case 6:   // the ladder: five loops, calm to frenzied
            {
                for (int s = 0; s < 5; ++s)
                {
                    const float x = 8.0f + (W - 16.0f) * (float) s / 5.0f, w = (W - 16.0f) / 5.0f - 6.0f;
                    const float h = (H - 10.0f) * (0.2f + 0.8f * (float) s / 4.0f);
                    juce::Path z;
                    const int segs = 6 + 4 * s;
                    z.startNewSubPath (x, H - 4.0f);
                    for (int i = 0; i <= segs; ++i)
                    {
                        const float xx = x + w * (float) i / (float) segs;
                        z.lineTo (xx, H - 4.0f - h * (0.5f + 0.5f * hsh (i + 13 * s, 2.0f)));
                    }
                    z.lineTo (x + w, H - 4.0f);
                    z.closeSubPath();
                    g.setColour (gold.withAlpha (0.25f + 0.15f * (float) s));
                    g.fillPath (z);
                }
                break;
            }
            case 7:   // the actions: four bursts, one tick under each per variation
            {
                const int nv = juce::jlimit (1, 16, juce::roundToInt (p.getParam (pVariations)));
                for (int a = 0; a < kNumActions; ++a)
                {
                    const float cx = W * ((float) a + 0.5f) / 4.0f, cy = H * 0.42f;
                    for (int i = 0; i < 9; ++i)
                    {
                        const float ang = (float) i / 9.0f * juce::MathConstants<float>::twoPi + (float) a;
                        const float r1 = 3.0f, r2 = 7.0f + 5.0f * hsh (i + 9 * a, 1.0f);
                        g.setColour (gold.withAlpha (0.7f));
                        g.drawLine (cx + r1 * std::cos (ang), cy + r1 * std::sin (ang), cx + r2 * std::cos (ang), cy + r2 * std::sin (ang), 1.0f);
                    }
                    const float tw = juce::jmin (3.0f, (W / 4.0f - 6.0f) / (float) nv);
                    g.setColour (skc::dim);
                    for (int k = 0; k < nv; ++k)
                        g.fillRect (cx - tw * (float) nv * 0.5f + tw * (float) k, H - 7.0f, juce::jmax (1.0f, tw - 1.0f), 3.0f);
                }
                break;
            }
            default:   // the files: a row of sheets, a wave on each
            {
                for (int i = 0; i < 8; ++i)
                {
                    const float x = 12.0f + (W - 24.0f) * (float) i / 8.0f;
                    const auto sh = juce::Rectangle<float> (x, 6.0f + 2.0f * (float) (i % 2), 22.0f, H - 14.0f);
                    g.setColour (skc::panel); g.fillRect (sh);
                    g.setColour (dimGold); g.drawRect (sh, 1.0f);
                    g.setColour (gold.withAlpha (0.7f));
                    for (int k = 0; k < 8; ++k)
                    {
                        const float hh = 2.0f + 8.0f * hsh (k + 8 * i, 4.0f);
                        g.fillRect (sh.getX() + 3.0f + 2.0f * (float) k, sh.getCentreY() - hh * 0.5f, 1.0f, hh);
                    }
                }
                break;
            }
        }
    }

    //==========================================================================
    // The gear's pop-up: listening and the MIDI map (the card-effects switch is added under it).
    class SettingsPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit SettingsPanel (sk::SkProcessorBase& p) : proc (p)
        {
            headphones = std::make_unique<sk::ui::ToggleRow> (p, p.headphonesParam(), "Headphones (Binaural)");
            lfe = std::make_unique<sk::ui::Row> (p, p.lfeParam(), "LFE Send");
            headphones->setBounds (14, 30, 272, 22);
            lfe->setBounds (14, 56, 272, 22);
            addAndMakeVisible (*headphones);
            addAndMakeVisible (*lfe);
            midi = std::make_unique<sk::ui::Note> ("MIDI on any channel. C1 to Eb1 (notes 36 to 39) fire Scatter, Swarm passes, Gather and Burst out, "
                                                   "velocity how hard. A note from E1 (40) up runs the swarm while held, its velocity an Agitation burst. "
                                                   "The mod wheel adds Agitation.");
            const int mh = midi->heightFor (272);
            midi->setBounds (14, 112, 272, mh);
            addAndMakeVisible (*midi);
            setSize (300, 112 + mh + 12);
            update();
            sk::motion::decorateSliders (*this);
            startTimerHz (5);
        }
        ~SettingsPanel() override { stopTimer(); }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::panel);
            g.setColour (skc::brass);
            g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.15f));
            g.drawText ("LISTENING", 14, 8, 272, 16, juce::Justification::centredLeft, false);
            g.drawText ("PLAYING IT FROM MIDI", 14, 90, 272, 16, juce::Justification::centredLeft, false);
        }

    private:
        void timerCallback() override { update(); }
        void update()
        {
            const bool surround = proc.getOutputMode() >= 2;
            lfe->setDimmed (! surround, "5.1 / 7.1 only");
            headphones->setAlpha (surround ? 0.4f : 1.0f);
            headphones->setInterceptsMouseClicks (! surround, ! surround);
        }

        sk::SkProcessorBase& proc;
        std::unique_ptr<sk::ui::ToggleRow> headphones;
        std::unique_ptr<sk::ui::Row> lfe;
        std::unique_ptr<sk::ui::Note> midi;
    };

    template <class T> void refreshIf (juce::Component* c) { if (auto* t = dynamic_cast<T*> (c)) t->refresh(); }
}

juce::AudioProcessorEditor* PestilenceTraits::createEditor (sk::SkProcessorBase& p)
{
    pestilencePalette();
    skc::useSoftSkin();   // the soft skin (SkUI.h), in Pestilence's own bile green
    skc::softBackTint = true;   // the window behind everything fades to a deep, sickly olive from halfway down
    skc::softBackColour = juce::Colour (0xff36320f);
    return sk::ui::makeEditor<PestilenceEditor> (static_cast<PestilenceProcessor&> (p));
}

//==============================================================================
SwarmMap::SwarmMap (PestilenceProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
    setTooltip ("The swarm from above, you in the middle facing up: each creature a dot (Kind A in green, Kind B in bone), a full voice ringed, "
                "the rest a faint cloud. Drag: up and down for Distance, sideways for Spread. Double-click puts both back.");
}

void SwarmMap::tick() { typed.copyView (view); }

void SwarmMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const auto& v = view;
    const float cx = kCx, cy = kCy, rad = kRad;

    // the scale follows the swarm (Distance and Spread), eased so a slider move does not jump the picture
    const float want = juce::jlimit (3.0f, 40.0f, (param (pDistance) + 1.4f * param (pSpread)) * 1.25f + 1.0f);
    range += (want - range) * 0.15f;
    const float k = rad / range;
    auto at = [&] (float x, float y) { return juce::Point<float> (cx + x * k, cy - y * k); };

    // a pool of light under the circle
    {
        const auto glowC = skc::grimoireAccent().glow;
        g.setGradientFill (juce::ColourGradient (glowC.withAlpha (0.8f), cx, cy, glowC.withAlpha (0.0f), cx + rad + 30.0f, cy, true));
        g.fillEllipse (cx - rad - 30.0f, cy - rad - 30.0f, (rad + 30.0f) * 2.0f, (rad + 30.0f) * 2.0f);
    }

    // cross hairs, the distance rings (dashed), FRONT
    {
        const float dots[] = { 1.0f, 5.0f };
        g.setColour (skc::border.withAlpha (0.55f));
        g.drawDashedLine (juce::Line<float> (cx, cy - rad - 4.0f, cx, cy + rad + 4.0f), dots, 2, 1.0f);
        g.drawDashedLine (juce::Line<float> (cx - rad - 12.0f, cy, cx + rad + 12.0f, cy), dots, 2, 1.0f);
    }
    for (float m : { 1.0f, 2.0f, 5.0f, 10.0f, 20.0f, 40.0f })
    {
        const float rr = m * k;
        if (rr > rad + 1.0f || rr < 12.0f) continue;
        dashedRing (g, { cx, cy }, rr, 0.32f);
        ringLabel (g, { cx + rr * 0.71f + 3.0f, cy - rr * 0.71f - 2.0f }, juce::String ((int) m) + " M");
    }
    g.setColour (skc::brass.withAlpha (0.5f));
    g.setFont (grimoire::on() ? grimoire::display (11.0f) : skc::title (9.5f));
    g.drawText ("FRONT", juce::Rectangle<float> (cx - 40.0f, 2.0f, 80.0f, 14.0f), juce::Justification::centred, false);

    // the mass: a faint cloud per direction, as thick as the creatures it stands for
    const float lit = juce::jlimit (0.25f, 1.0f, v.gate);
    for (int q = 0; q < kSectors; ++q)
    {
        const float n = v.cloudLvl[q];
        if (n < 0.05f) continue;
        const float a = v.cloudAz[q], d = juce::jlimit (0.3f, range, v.cloudDist[q]);
        const auto pp = at (std::sin (a) * d, std::cos (a) * d);
        const float sz = juce::jlimit (12.0f, rad * 0.8f, (8.0f + 4.0f * std::sqrt (n)) * 0.4f + param (pSpread) * k * 0.7f);
        const float al = juce::jlimit (0.0f, 0.3f, 0.05f + 0.035f * std::sqrt (n)) * juce::jlimit (0.0f, 1.0f, v.gate * 1.5f + 0.15f);
        g.setGradientFill (juce::ColourGradient (colA().withAlpha (al), pp.x, pp.y, colA().withAlpha (0.0f), pp.x + sz, pp.y, true));
        g.fillEllipse (juce::Rectangle<float> (sz * 2.0f, sz * 2.0f).withCentre (pp));
    }

    // where the behaviour puts the swarm's middle
    {
        const auto pp = at (v.ax, v.ay);
        g.setColour (skc::dim.withAlpha (0.7f));
        g.drawLine (pp.x - 5.0f, pp.y, pp.x + 5.0f, pp.y, 1.0f); g.drawLine (pp.x, pp.y - 5.0f, pp.x, pp.y + 5.0f, 1.0f);
    }

    // every agent: Kind A in the accent, Kind B in bone; a full voice is ringed and glows
    const int ka = choiceOf (typed, pKindA);
    const auto area = juce::Rectangle<float> (cx - rad - 30.0f, 4.0f, (rad + 30.0f) * 2.0f, (float) getHeight() - 34.0f);
    for (int i = 0; i < v.n; ++i)
    {
        const float lv = juce::jlimit (0.0f, 1.0f, v.lv[i]);
        if (lv < 0.02f) continue;
        auto pp = at (v.x[i], v.y[i]);
        pp.x = juce::jlimit (area.getX(), area.getRight(), pp.x); pp.y = juce::jlimit (area.getY(), area.getBottom(), pp.y);
        const juce::Colour col = v.kind[i] == ka ? colA() : colB();
        if (v.voiced[i])
        {
            glow (g, pp, 9.0f, col, 0.35f * lv * lit);
            g.setColour (col.withAlpha (lv * lit));
            g.fillEllipse (juce::Rectangle<float> (4.6f, 4.6f).withCentre (pp));
            g.setColour (col.withAlpha (0.6f * lv * lit));
            g.drawEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (pp), 1.0f);
        }
        else
        {
            g.setColour (col.withAlpha (0.55f * lv * lit));
            g.fillEllipse (juce::Rectangle<float> (2.8f, 2.8f).withCentre (pp));
        }
    }

    // you, facing up, in a gold ring
    if (sk::fx::plateWanted() && ! sk::fx::wakeOnly() && sk::fx::mode() != sk::fx::off) sk::fx::sigil (g, { cx, cy }, (float) time, outSm);   // (card effects on)
    g.setColour (skc::brass.withAlpha (0.8f));
    g.drawEllipse (cx - 10.0f, cy - 10.0f, 20.0f, 20.0f, 0.8f);
    juce::Path head; head.addTriangle (cx, cy - 6.5f, cx - 4.5f, cy + 4.0f, cx + 4.5f, cy + 4.0f);
    g.setColour (skc::text); g.fillPath (head);

    // the read-out over the circle's corners: how many, and whether it runs
    {
        const bool running = v.running || v.action >= 0;
        g.setFont (grimoire::on() ? grimoire::display (12.5f) : skc::sans (10.5f));
        g.setColour (skc::text.withAlpha (0.85f));
        g.drawFittedText (juce::String (v.alive) + (v.alive == 1 ? " creature" : " creatures"), juce::Rectangle<int> (244, 6, 120, 16), juce::Justification::centredLeft, 1, 0.8f);
        g.setColour (running ? skc::brass : skc::dim);
        g.drawFittedText (running ? "Running" : "Resting", juce::Rectangle<int> (504, 6, 120, 16), juce::Justification::centredRight, 1, 0.8f);
        g.setColour (skc::dim);
        g.setFont (skc::sans (10.0f));
        g.drawFittedText (juce::String (v.voices) + " heard up close", juce::Rectangle<int> (244, 22, 120, 14), juce::Justification::centredLeft, 1, 0.8f);
        if (running)
            g.drawFittedText ("agitation " + juce::String (juce::roundToInt (100.0f * v.agit)) + " %", juce::Rectangle<int> (504, 22, 120, 14), juce::Justification::centredRight, 1, 0.8f);
    }
    if (! v.running && v.action < 0)
        infoBox (g, { cx - 118.0f, cy + 24.0f, 236.0f, 22.0f }, "Resting: Run, a held note or Hold wakes it");

    endClip (g);
}

void SwarmMap::mouseDown (const juce::MouseEvent& e) { dragStart = e.position; dragBegin (pDistance, pSpread); }

void SwarmMap::mouseDrag (const juce::MouseEvent& e)
{
    // Distance and Spread move on a log scale: a pixel is a share of the value, so near and far feel the same
    dragSet (pDistance, dragV0 * std::exp ((dragStart.y - e.position.y) * 0.012f));
    dragSet (pSpread, dragH0 * std::exp ((e.position.x - dragStart.x) * 0.012f));
}

void SwarmMap::mouseUp (const juce::MouseEvent&) { dragEnd(); }
void SwarmMap::mouseDoubleClick (const juce::MouseEvent&) { resetParams ({ pDistance, pSpread }); }

//==============================================================================
PestilenceEditor::PestilenceEditor (PestilenceProcessor& p)
    : Editor (p, { "Pesti", "lence", "a swarm all round you",
                   "PESTILENCE", "SWARM SUMMONER", { "SWARM", "EXPORT" }, sk::ui::Emblem::skull, 3, "BOOK I", 1, 6 }),
      typed (p), map (p)
{
    setMap (map);
    setTightRows();   // a dial and three rows under each picture, with the page tabs above the cards
    setPosterArtHeight (43);   // the card pictures clear of the controls under them

    // ---- the plate (860 x 212): the creatures on the left, the swarm in the middle, Behaviour and the actions on the right
    auto keep = [this] (juce::Component* c) { live.push_back (c); return c; };

    keep (plate (std::make_unique<Caption> ("KIND A", [this] { return juce::String (kKindChoices[juce::jlimit (0, kNumKinds - 1, choiceOf (proc, pKindA))]); },
                                            [] { return colA(); }), { 18, 8, 206, 18 }));
    keep (plate (std::make_unique<KindPicker> (proc, pKindA, [] { return colA(); }, std::function<bool()>()), { 16, 28, 210, 76 }));
    keep (plate (std::make_unique<Caption> ("KIND B", [this]
                                            {
                                                return juce::String (kKindChoices[juce::jlimit (0, kNumKinds - 1, choiceOf (proc, pKindB))])
                                                     + ", " + fmt (pBlend) + " of them";
                                            }, [] { return colB(); }), { 18, 110, 206, 18 }));
    keep (plate (std::make_unique<KindPicker> (proc, pKindB, [] { return colB(); }, [this] { return proc.getParam (pBlend) < 0.5f; }), { 16, 130, 210, 76 }));

    plate (std::make_unique<Caption> ("BEHAVIOUR"), { 640, 8, 160, 18 });
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, pBehaviour, 2);
        cg->setListStyle (true);
        plate (std::move (cg), { 636, 30, 208, 78 });
    }
    plate (std::make_unique<Caption> ("ACTIONS"), { 640, 112, 200, 18 });
    {
        static const char* const label[kNumActions] = { "Scatter", "Swarm passes", "Gather", "Burst out" };
        static const char* const help[kNumActions] =
        {
            "Scatter: the swarm bursts outward from its middle, flees and settles again.",
            "Swarm passes: they stream in from one side, sweep past you and away.",
            "Gather: they stream in from all round to the swarm's middle and close in.",
            "Burst out of a hole: they pour out of a hole or a crack in front of you and spread."
        };
        for (int a = 0; a < kNumActions; ++a)
        {
            auto pad = std::make_unique<ActionPad> (label[a], kNoteScatter + a,
                [this, a] { const auto& vv = map.current(); return vv.action == a ? 1.0f - juce::jlimit (0.0f, 1.0f, vv.actionProg) : 0.0f; },
                [this, a] { typed.postEvent (Dsp::evAction, (float) a, 1.0f); });
            pad->setTooltip (juce::String (help[a]) + " The swarm runs while the action plays, even when Run is Off. MIDI note "
                             + juce::String (kNoteScatter + a) + " (" + noteName (kNoteScatter + a) + ") does the same, its velocity how hard.");
            keep (plate (std::move (pad), { 636 + (a % 2) * 105, 130 + (a / 2) * 39, 103, 37 }));
        }
    }

    // under the swarm: Run, Hold, Silence
    plate (std::make_unique<Caption> ("RUN"), { 244, 186, 36, 22 });
    plate (std::make_unique<sk::ui::ChoiceGrid> (proc, pRun, 3), { 280, 184, 186, 26 });
    {
        auto h = std::make_unique<sk::ui::TextButton> ("HOLD");
        h->setTooltip ("Keeps the swarm running while it is lit, whatever Run says, like a held note. It is not saved with the session.");
        h->onClick = [this] { typed.postEvent (Dsp::evHold, map.current().hold ? 0.0f : 1.0f); };
        holdButton = plate (std::move (h), { 472, 185, 74, 24 });
        auto s = std::make_unique<sk::ui::TextButton> ("SILENCE");
        s->setTooltip ("Lets go of Hold, held notes and a running action; the swarm fades out unless Run keeps it going.");
        s->onClick = [this] { typed.postEvent (Dsp::evPanic); };
        plate (std::move (s), { 550, 185, 78, 24 });
    }

    {
        auto gr = std::make_unique<Gear>();
        gr->onClick = [this] { openSettings(); };
        gear = plate (std::move (gr), { 822, 4, 24, 24 });
    }

    // ---- page SWARM: the cards in the order the sound is made and flows
    auto art = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box)
                                                                               { drawArt (which, g, box, proc, map.current()); });
    };
    auto body = [this] (std::unique_ptr<CardBody> b)
    {
        const int h = b->heightNeeded (144);
        return custom (0, std::move (b), h);
    };
    auto rowOf = [this] (int param, const juce::String& label = {}) { return std::make_unique<sk::ui::Row> (proc, param, label); };

    wideCard (0, "THE SWARM", "what, how many, how big", art (0));
    {
        auto b = std::make_unique<CardBody> (proc, pCount);
        b->add (rowOf (pBlend));
        b->add (rowOf (pSize));
        b->add (rowOf (pSeed));
        body (std::move (b));
    }

    wideCard (0, "THE MOOD", "how wild, how fast", art (1));
    {
        auto b = std::make_unique<CardBody> (proc, pAgitation);
        b->add (rowOf (pSpeed));
        b->setNote ("The main control for a game. Held notes and the mod wheel add to it.");
        body (std::move (b));
    }

    wideCard (0, "THE PLACE", "where they crawl", art (2));
    row (0, pDistance);
    row (0, pSpread);
    row (0, pHeight);
    custom (0, std::make_unique<SmallLabel> ("Surface"), 14);
    choices (0, pSurface, 3, 22);

    wideCard (0, "THE ROOM", "what it rings in", art (3));
    {
        auto b = std::make_unique<CardBody> (proc, pRoom);
        b->setNote ("A small room of eight echoes. The far creatures send more to it.");
        body (std::move (b));
    }

    wideCard (0, "THE HEFT", "weight, density, punch", art (9));
    {
        auto b = std::make_unique<CardBody> (proc, pHeft);
        b->add (rowOf (pSmash));
        b->add (rowOf (pPunch));
        b->setNote ("The weight under the swarm, as in Carrion.");
        body (std::move (b));
    }

    wideCard (0, "THE OUTPUT", "what leaves", art (4));
    {
        auto b = std::make_unique<CardBody> (proc, pVolume);
        lfeRow = b->add (rowOf (proc.lfeParam(), "LFE Send"));
        phonesRow = b->add (std::make_unique<sk::ui::ToggleRow> (proc, proc.headphonesParam(), "Headphones"));
        outCard = keep (b->add (std::make_unique<LimiterRow> ([this] { return map.current().gr; })));
        body (std::move (b));
    }

    // ---- page EXPORT: the game export, each set rendered in the background and dragged out
    auto renderSet = [this, keep] (int gI, const juce::String& help)
    {
        auto* b = button (1, "RENDER", [this, gI] { startRender (gI); });
        b->setTooltip (help);
        renderButtons[(size_t) gI] = b;
        auto ch = std::make_unique<SetChip>();
        ch->folder = [this, gI] { return renderers[(size_t) gI].latest(); };
        ch->busy = [this, gI] { return renderers[(size_t) gI].busy(); };
        ch->progress = [this, gI] { return ex[(size_t) gI].progress.load(); };
        ch->stale = [this, gI] { return stale (gI); };
        ch->onKept = [this, gI] (const juce::File& f) { ex[(size_t) gI].kept.addIfNotAlreadyThere (f.getFullPathName()); };
        keep (custom (1, std::move (ch), 32));
    };

    wideCard (1, "THE LOOP", "one loop, end into start", art (5));
    row (1, pLoopLen);
    renderSet (gLoop, "Renders the swarm as it is now into one seamless loop of Loop Length: the end crossfades into the start, so it repeats with no seam.");
    note (1, "Crossfaded end into start: it repeats with no seam.", 3);

    wideCard (1, "THE LADDER", "calm to frenzy", art (6));
    renderSet (gLadder, "Renders the same loop (same seed, same length) at five Agitation steps, 0 25 50 75 100, for a game to crossfade between.");
    note (1, "Five loops of Loop Length at Agitation 0, 25, 50, 75 and 100, the same seed, for a game to crossfade.", 5);

    wideCard (1, "THE ACTIONS", "one-shots, many takes", art (7));
    row (1, pVariations);
    renderSet (gActions, "Renders Variations takes of each of the four actions (Scatter, Swarm passes, Gather, Burst out), each starting and ending in silence.");
    note (1, "Every action, each take starting and ending in silence.", 3);

    wideCard (1, "THE FILES", "what you drag out", art (8), 3);
    custom (1, std::make_unique<sk::ui::ToggleRow> (proc, proc.headphonesParam(), "Headphones (binaural files)"), 22);
    keep (custom (1, std::make_unique<LiveNote> ([this]
    {
        const double sr = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0;
        const bool bin = proc.getParam (proc.headphonesParam()) > 0.5f;
        return "24-bit WAV at " + juce::String (sr / 1000.0, 1) + " kHz, " + (bin ? "binaural" : "stereo")
             + ", named like Pestilence_Rats_Loop_Agit3.wav. A set made from older settings says so.";
    }), 34));
    note (1, "Renders run in the background while you play. Drag a set onto your DAW or a folder; right-click it to save copies "
             "or show the files. Sets never dragged out are removed when the window closes.", 4);

    enableLightMode();   // the light mode key (SkLight.h)
    finish();
    // card effects: on at Calm unless its own ON / OFF switch in the gear says OFF; a card shows them only while the pointer is on it
    // (or one of its controls is turned), then they fade
    sk::fx::useOwnSwitch ("pestilence");
    cardFxWakeOnPointer();
    enableCardFx (true);
}

PestilenceEditor::~PestilenceEditor()
{
    for (auto& r : renderers) r.stop();
    // renders this window made that never went to the DAW or a folder are removed; older sets beyond 24 too
    for (auto& e : ex)
        for (const auto& path : e.written)
            if (! e.kept.contains (path)) juce::File (path).deleteRecursively();
    auto sets = sk::render::renderFolder ("Pestilence").findChildFiles (juce::File::findDirectories, false);
    std::sort (sets.begin(), sets.end(), [] (const juce::File& a, const juce::File& b) { return a.getLastModificationTime() > b.getLastModificationTime(); });
    for (int i = 24; i < sets.size(); ++i) sets.getReference (i).deleteRecursively();
}

void PestilenceEditor::openSettings()
{
    if (gear == nullptr) return;
    juce::CallOutBox::launchAsynchronously (withFxSwitch (std::make_unique<SettingsPanel> (proc)), getLocalArea (gear, gear->getLocalBounds()), this);
}

// what a render is made from: every parameter and the Headphones switch
std::vector<float> PestilenceEditor::settingsNow() const
{
    std::vector<float> s ((size_t) kNumParams + 1);
    for (int i = 0; i < kNumParams; ++i) s[(size_t) i] = proc.getParam (i);
    s[(size_t) kNumParams] = proc.getParam (proc.headphonesParam());
    return s;
}

bool PestilenceEditor::stale (int gI) const
{
    const auto now = settingsNow();
    const auto& was = ex[(size_t) gI].madeFrom;
    if (was.size() != now.size()) return true;
    for (int i = 0; i < kNumParams; ++i)
    {
        if (i == pRun) continue;
        if (i == pVariations && gI != gActions) continue;
        if (i == pLoopLen && gI == gActions) continue;
        if (std::abs (was[(size_t) i] - now[(size_t) i]) > 1.0e-5f) return true;
    }
    return std::abs (was.back() - now.back()) > 1.0e-5f;   // headphones
}

void PestilenceEditor::startRender (int group)
{
    const auto snap = settingsNow();
    auto& e = ex[(size_t) group];
    e.madeFrom = snap;
    e.progress.store (0.0f);
    const double sr = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0;
    const sk::OutMode mode = snap.back() > 0.5f ? sk::OutMode::binaural : sk::OutMode::stereo;
    static const char* const groupName[kGroups] = { "Loop", "Ladder", "Actions" };
    const auto dir = sk::render::renderFolder ("Pestilence").getChildFile (
        juce::String (groupName[group]) + "-" + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S") + "-" + juce::String (juce::Random::getSystemRandom().nextInt (9000) + 1000));
    e.written.add (dir.getFullPathName());
    std::atomic<float>* prog = &e.progress;

    renderers[(size_t) group].request ([snap, sr, mode, group, dir, prog] (juce::File& out, const std::atomic<bool>& cancel) -> bool
    {
        const float* vals = snap.data();
        if (! dir.createDirectory()) return false;
        bool ok = true;
        Clip clip;
        if (group == gLoop)
        {
            ok = renderLoop (vals, sr, vals[pLoopLen], -1.0, mode, clip, &cancel)
              && sk::render::writeWav (dir.getChildFile (loopName (vals, 0)), clip.L, clip.R, sr);
            prog->store (1.0f);
        }
        else if (group == gLadder)
        {
            for (int st = 0; st < 5 && ok; ++st)
            {
                ok = renderLoop (vals, sr, vals[pLoopLen], kLadder[st], mode, clip, &cancel)
                  && sk::render::writeWav (dir.getChildFile (loopName (vals, st + 1)), clip.L, clip.R, sr);
                prog->store ((float) (st + 1) / 5.0f);
            }
        }
        else
        {
            const int n = juce::jlimit (1, 16, (int) std::lround (vals[pVariations]));
            for (int a = 0; a < kNumActions && ok; ++a)
                for (int k = 0; k < n && ok; ++k)
                {
                    ok = renderAction (vals, sr, a, k, mode, clip, &cancel)
                      && sk::render::writeWav (dir.getChildFile (actionName (vals, a, k)), clip.L, clip.R, sr);
                    prog->store ((float) (a * n + k + 1) / (float) (kNumActions * n));
                }
        }
        if (! ok || cancel.load()) { dir.deleteRecursively(); return false; }
        out = dir;
        return true;
    });
}

void PestilenceEditor::tick()
{
    const auto& v = map.current();
    if (holdButton != nullptr && holdButton->getToggleState() != v.hold) holdButton->setToggleState (v.hold, juce::dontSendNotification);

    // the kit dims these only in its own output section: the same here
    const bool surround = proc.getOutputMode() >= 2;
    if (lfeRow != nullptr) lfeRow->setDimmed (! surround, "5.1 / 7.1 only");
    if (phonesRow != nullptr) { phonesRow->setAlpha (surround ? 0.4f : 1.0f); phonesRow->setInterceptsMouseClicks (! surround, ! surround); }

    for (int gI = 0; gI < kGroups; ++gI)
        if (auto* b = renderButtons[(size_t) gI])
        {
            const juce::String t = renderers[(size_t) gI].busy() ? "RENDERING..." : "RENDER";
            if (b->getButtonText() != t) b->setButtonText (t);
        }

    for (auto* c : live)
    {
        refreshIf<Caption> (c); refreshIf<KindPicker> (c); refreshIf<ActionPad> (c); refreshIf<LimiterRow> (c); refreshIf<LiveNote> (c);
        if (dynamic_cast<SetChip*> (c) != nullptr && c->isShowing()) c->repaint();
    }

    // the speaker meters in card V's picture
    if (outCard != nullptr && outCard->isShowing())
        if (auto* cardBody = outCard->getParentComponent())
            if (auto* page = cardBody->getParentComponent())
                page->repaint (cardBody->getX() - 10, 0, cardBody->getWidth() + 20, 80);
}

void PestilenceEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("AGITATION");   values.add (fmt (pAgitation));
    labels.add ("BEHAVIOUR");   values.add (fmt (pBehaviour));
    labels.add ("RUN");         values.add (fmt (pRun));
    rightLabel = "THE SWARM";
    rightValue = juce::String ((int) std::round (proc.getParam (pCount))) + " " + fmt (pKindA).toLowerCase();
    if (proc.getParam (pBlend) >= 0.5f && juce::roundToInt (proc.getParam (pKindB)) != juce::roundToInt (proc.getParam (pKindA)))
        rightValue << " and " << fmt (pKindB).toLowerCase();
}
