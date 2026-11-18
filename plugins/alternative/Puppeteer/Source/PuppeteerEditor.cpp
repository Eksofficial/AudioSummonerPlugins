#include "PuppeteerEditor.h"

using namespace ppt;

namespace
{
    // Velvet black, old gold thread and one crimson
    void puppeteerPalette()
    {
        skc::classic() = { juce::Colour (0xff0d0a0c), juce::Colour (0xff161014), juce::Colour (0xff0b080a), juce::Colour (0xff3a2a2c),
                           juce::Colour (0xff4e3a32), juce::Colour (0xfff0e2c8), juce::Colour (0xff9c8a72), juce::Colour (0xffd8aa4c),
                           juce::Colour (0xffa8b4c0), juce::Colour (0xffb83a3a), juce::Colour (0xff3a2420), juce::Colour (0xfffff0c8),
                           juce::Colour (0xffe0503c), juce::Colour (0xff161014), juce::Colour (0xff4a3420) };
        skc::grimoireAccent() = { juce::Colour (0xffd8aa4c), juce::Colour (0xffffd27a), juce::Colour (0xffc04040), juce::Colour (0xff5a3a14) };
    }

    juce::Colour gold()    { return skc::brass; }
    juce::Colour crimson() { return skc::rust; }

    // what every part of the window reads: the engine's last snapshot and a short history of each source
    struct Shared
    {
        Dsp::View v {};
        bool have = false;
        static constexpr int kHist = 128;
        float hist[kNumSources][kHist] {};
        int pos = 0;
        int sel = 0;
        std::function<void (int)> select;
    };
    Shared* shared = nullptr;   // one editor at a time owns it (set in the constructor)

    float valueOf (int s) { return shared != nullptr && shared->have ? shared->v.value[s] : 0.0f; }
    bool isPeriodic (int s) { return s >= srcLfo && s < srcLfo + 6; }

    // which sources run now (for the dots on the grid)
    int threadCount (const PuppeteerProcessor& p, int src)
    {
        int n = 0;
        for (auto& t : p.threads()) if (t.src == src) ++n;
        return n;
    }

    void drawBar (juce::Graphics& g, juce::Rectangle<float> r, float v, bool bipolar, juce::Colour c)
    {
        g.setColour (skc::bg.withAlpha (0.7f));
        g.fillRoundedRectangle (r, 1.5f);
        v = juce::jlimit (-1.0f, 1.0f, v);
        if (bipolar)
        {
            const float mid = r.getCentreX(), x = mid + v * r.getWidth() * 0.5f;
            g.setColour (c);
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (mid, x), r.getY(), juce::jmax (mid, x), r.getBottom()));
            g.setColour (skc::line);
            g.drawVerticalLine ((int) mid, r.getY(), r.getBottom());
        }
        else
        {
            g.setColour (c);
            g.fillRect (r.withWidth (r.getWidth() * juce::jlimit (0.0f, 1.0f, v)));
        }
    }

    //==========================================================================
    class Gear : public juce::Button
    {
    public:
        Gear() : juce::Button ("extras") {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto b = getLocalBounds().toFloat().reduced (3.0f);
            const auto c = b.getCentre();
            const float r = b.getWidth() * 0.5f;
            g.setColour (down || over ? skc::text : gold());
            for (int i = 0; i < 8; ++i)
            {
                const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi;
                g.drawLine (c.x + std::cos (a) * r * 0.7f, c.y + std::sin (a) * r * 0.7f, c.x + std::cos (a) * r, c.y + std::sin (a) * r, 2.2f);
            }
            g.drawEllipse (c.x - r * 0.68f, c.y - r * 0.68f, r * 1.36f, r * 1.36f, 1.4f);
            g.drawEllipse (c.x - r * 0.26f, c.y - r * 0.26f, r * 0.52f, r * 0.52f, 1.2f);
        }
    };

    // a choice as a stepper: label above, the choice between two arrows (left third = previous)
    class ChoiceStep : public juce::Component, public juce::SettableTooltipClient,
                       private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
    {
    public:
        ChoiceStep (sk::SkProcessorBase& p, int paramIndex, const juce::String& labelText)
            : proc (p), idx (paramIndex), label (labelText)
        {
            setTooltip (p.paramHelp (paramIndex));
            proc.state->addParameterListener (proc.info (idx).id, this);
        }
        ~ChoiceStep() override { proc.state->removeParameterListener (proc.info (idx).id, this); cancelPendingUpdate(); }
        void paint (juce::Graphics& g) override
        {
            const int n = proc.info (idx).numChoices, cur = juce::jlimit (0, n - 1, (int) std::lround (proc.getParam (idx)));
            g.setFont (skc::sans (11.5f));
            g.setColour (skc::dim);
            g.drawText (skc::tr (label), 0, 0, getWidth(), 15, juce::Justification::centredLeft, true);
            const auto box = juce::Rectangle<float> (0.0f, 16.0f, (float) getWidth(), (float) getHeight() - 16.0f).reduced (0.5f);
            g.setColour (skc::bg.withAlpha (0.6f));
            g.fillRoundedRectangle (box, 3.0f);
            g.setColour (hover ? gold() : skc::border);
            g.drawRoundedRectangle (box, 3.0f, 1.0f);
            for (int side = 0; side < 2; ++side)
            {
                const float x = side == 0 ? box.getX() + 8.0f : box.getRight() - 8.0f, d = side == 0 ? 1.0f : -1.0f, cy = box.getCentreY();
                juce::Path ch;
                ch.startNewSubPath (x + d * 2.5f, cy - 3.5f);
                ch.lineTo (x - d * 1.5f, cy);
                ch.lineTo (x + d * 2.5f, cy + 3.5f);
                g.setColour (hover && ((side == 0) == (hoverX < getWidth() / 3)) ? gold() : skc::dim);
                g.strokePath (ch, juce::PathStrokeType (1.2f));
            }
            g.setColour (skc::text);
            g.setFont (skc::sans (11.0f, true));
            g.drawFittedText (skc::tr (juce::String (proc.info (idx).choices[cur])), box.toNearestInt().reduced (15, 0), juce::Justification::centred, 1, 0.7f);
        }
        void mouseMove (const juce::MouseEvent& e) override { hover = true; hoverX = e.x; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const int n = proc.info (idx).numChoices, cur = (int) std::lround (proc.getParam (idx));
            const int next = e.x < getWidth() / 3 ? (cur + n - 1) % n : (cur + 1) % n;
            proc.setParamFromUi (idx, (float) next);
            repaint();
        }
    private:
        void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
        void handleAsyncUpdate() override { repaint(); }
        sk::SkProcessorBase& proc;
        int idx;
        juce::String label;
        bool hover = false;
        int hoverX = 0;
    };

    // a column of controls: sliders, steppers, switches, buttons, notes
    class Stack : public juce::Component
    {
    public:
        explicit Stack (sk::SkProcessorBase& p, int rowAdvance = 33) : proc (p), adv (rowAdvance) {}
        sk::ui::Row* slider (int param, const juce::String& label = {})
        {
            auto r = std::make_unique<sk::ui::Row> (proc, param, label);
            r->setStacked (true);
            auto* raw = r.get();
            add (std::move (r), 30, adv);
            return raw;
        }
        void toggle (int param, const juce::String& label = {}) { add (std::make_unique<sk::ui::ToggleRow> (proc, param, label), 22, 26); }
        void stepper (int param, const juce::String& label) { add (std::make_unique<ChoiceStep> (proc, param, label), 30, adv); }
        sk::ui::TextButton* button (const juce::String& text, std::function<void()> fn)
        {
            auto b = std::make_unique<sk::ui::TextButton> (text);
            b->onClick = std::move (fn);
            auto* raw = b.get();
            add (std::move (b), 26, 30);
            return raw;
        }
        void note (const juce::String& text)
        {
            auto n = std::make_unique<sk::ui::Note> (text);
            notes.push_back (n.get());
            add (std::move (n), 15, 19);
        }
        void resized() override
        {
            int y = 0;
            for (auto& e : es)
            {
                int h = e.h, a = e.a;
                for (auto* n : notes) if (n == e.c.get()) { h = juce::jmin (n->heightFor (getWidth()), juce::jmax (0, getHeight() - y)); a = h + 4; }
                e.c->setBounds (0, y, getWidth(), h);
                y += a;
            }
        }
    private:
        struct E { std::unique_ptr<juce::Component> c; int h, a; };
        void add (std::unique_ptr<juce::Component> c, int h, int a) { addAndMakeVisible (*c); es.push_back ({ std::move (c), h, a }); }
        sk::SkProcessorBase& proc;
        int adv;
        std::vector<E> es;
        std::vector<sk::ui::Note*> notes;
    };
}

//==============================================================================
namespace pptui
{
    // ---- the 25 sources (plate, left)
    class SourceGrid : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit SourceGrid (PuppeteerProcessor& p) : proc (p) {}
        static constexpr int kCols = 5, kRows = 5, kGap = 4;
        juce::Rectangle<float> chip (int s) const
        {
            const float w = ((float) getWidth() - kGap * (kCols - 1)) / kCols, h = ((float) getHeight() - kGap * (kRows - 1)) / kRows;
            const int c = s % kCols, r = s / kCols;
            return { (float) c * (w + kGap), (float) r * (h + kGap), w, h };
        }
        void paint (juce::Graphics& g) override
        {
            const float pulse = 0.5f + 0.5f * std::sin ((float) (juce::Time::getMillisecondCounter() % 1000) / 1000.0f * juce::MathConstants<float>::twoPi);
            for (int s = 0; s < kNumSources; ++s)
            {
                const auto r = chip (s);
                const bool on = shared != nullptr && shared->sel == s;
                const bool learning = proc.isLearning() && proc.learnSource() == s;
                const int n = threadCount (proc, s);
                g.setColour ((on ? gold().withAlpha (0.18f) : skc::panel.withAlpha (0.85f)));
                g.fillRoundedRectangle (r, 3.0f);
                g.setColour (learning ? crimson().withAlpha (0.5f + 0.5f * pulse) : (on ? gold() : (s == hover ? skc::dim : skc::border)));
                g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, on || learning ? 1.6f : 1.0f);
                g.setColour (on ? skc::text : (n > 0 ? skc::text.withAlpha (0.85f) : skc::dim));
                g.setFont (skc::sans (10.0f, true));
                g.drawFittedText (kSourceShort[s], r.reduced (4.0f, 2.0f).withHeight (14.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
                // threads: a gold bead per thread (up to 4)
                for (int k = 0; k < juce::jmin (4, n); ++k)
                {
                    g.setColour (gold());
                    g.fillEllipse (r.getRight() - 7.0f - (float) k * 5.0f, r.getY() + 5.0f, 3.5f, 3.5f);
                }
                const float v = valueOf (s);
                drawBar (g, juce::Rectangle<float> (r.getX() + 4.0f, r.getBottom() - 9.0f, r.getWidth() - 8.0f, 4.0f), v,
                         sourceBipolar (s, paramsNow().data()), on ? gold() : gold().withAlpha (0.55f));
            }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            for (int s = 0; s < kNumSources; ++s)
                if (chip (s).contains (e.position)) { if (shared != nullptr && shared->select) shared->select (s); return; }
        }
        void mouseMove (const juce::MouseEvent& e) override
        {
            int h = -1;
            for (int s = 0; s < kNumSources; ++s) if (chip (s).contains (e.position)) h = s;
            if (h != hover) { hover = h; setTooltip (h >= 0 ? juce::String (kSourceNames[h]) + ": click to choose it" : juce::String()); repaint(); }
        }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    private:
        std::array<float, kNumParams> paramsNow() const
        {
            std::array<float, kNumParams> a {};
            for (int i = 0; i < kNumParams; ++i) a[(size_t) i] = proc.getParam (i);
            return a;
        }
        PuppeteerProcessor& proc;
        int hover = -1;
    };

    // ---- the linked plugins (plate, right), with threads from the chosen source
    class LinkedPanel : public juce::Component
    {
    public:
        explicit LinkedPanel (PuppeteerProcessor& p) : proc (p) {}
        static constexpr int kHead = 24, kRowH = 28;
        float sourceX = 0.0f, sourceY = 96.0f;   // the grid's right edge and the chosen chip's height (this panel's coordinates): the threads start there

        void paint (juce::Graphics& g) override
        {
            const auto& L = proc.linked();
            const int sel = shared != nullptr ? shared->sel : 0;
            g.setColour (skc::panel.withAlpha (0.6f));
            g.fillRoundedRectangle (getLocalBounds().toFloat().withTrimmedLeft (60.0f), 4.0f);

            // the header: what LINK waits for, or how many plugins are linked
            g.setFont (skc::sans (11.0f, true));
            juce::String head;
            juce::Colour hc = gold();
            if (! proc.linkWorks()) { head = "THE LINK COULD NOT OPEN (no shared file)"; hc = crimson(); }
            else if (proc.slot() < 0) { head = "FOUR PUPPETEERS ARE ALREADY LINKED"; hc = crimson(); }
            else if (proc.isLearning()) { head = "LINK " + juce::String (kSourceNames[proc.learnSource()]).toUpperCase() + ": MOVE A CONTROL IN ANY LINKED PLUGIN  (click to cancel)"; hc = crimson(); }
            else if (L.empty()) head = "NO PLUGINS LINKED: LOAD SLUMBER OR AETHER ON ANY TRACK";
            else head = "LINKED PLUGINS (" + juce::String ((int) L.size()) + ")  -  click one to add a thread from " + juce::String (kSourceNames[sel]);
            g.setColour (hc);
            g.drawFittedText (head, juce::Rectangle<int> (68, 2, getWidth() - 74, kHead - 4), juce::Justification::centredLeft, 1, 0.7f);

            const int visible = (getHeight() - kHead) / kRowH;
            first = juce::jlimit (0, juce::jmax (0, (int) L.size() - visible), first);
            const float v = valueOf (sel);
            const float t = (float) (juce::Time::getMillisecondCounter() % 2000) / 2000.0f;
            for (int i = 0; i < visible && first + i < (int) L.size(); ++i)
            {
                const auto& l = L[(size_t) (first + i)];
                const auto r = rowRect (i);
                int nAll = 0, nSel = 0;
                float amt = 0.0f;
                for (auto& th : proc.threads())
                    if (th.target == l.id) { ++nAll; if (th.src == sel) { ++nSel; amt = juce::jmax (amt, std::abs (th.amount)); } }
                g.setColour (first + i == hover ? skc::panel.brighter (0.15f) : skc::panel);
                g.fillRoundedRectangle (r, 3.0f);
                g.setColour (nSel > 0 ? gold() : skc::border);
                g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, nSel > 0 ? 1.4f : 1.0f);
                g.setColour (l.colour.getAlpha() > 0 ? l.colour : skc::dim);
                g.fillRect (r.getX() + 3.0f, r.getY() + 5.0f, 4.0f, r.getHeight() - 10.0f);
                g.setColour (skc::text);
                g.setFont (skc::sans (11.5f, true));
                g.drawFittedText (l.title(), r.withTrimmedLeft (14.0f).withTrimmedRight (110.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
                g.setColour (skc::dim);
                g.setFont (skc::sans (10.5f));
                g.drawText (juce::String (nAll) + (nAll == 1 ? " thread" : " threads") + (nSel > 0 ? "  (" + juce::String (nSel) + " here)" : juce::String()),
                            r.withTrimmedRight (8.0f).toNearestInt(), juce::Justification::centredRight, false);
                if (nSel > 0)
                {
                    // a gold thread from the chosen source, a bead running along it with the source's value
                    juce::Path p;
                    const juce::Point<float> a (sourceX, sourceY), b (r.getX(), r.getCentreY());
                    p.startNewSubPath (a);
                    p.cubicTo (a.x + 30.0f, a.y, b.x - 30.0f, b.y, b.x, b.y);
                    g.setColour (gold().withAlpha (0.35f + 0.5f * amt));
                    g.strokePath (p, juce::PathStrokeType (0.8f + 1.6f * amt));
                    const float along = std::fmod (t + 0.5f * (v + 1.0f) * 0.3f, 1.0f);
                    const auto bead = p.getPointAlongPath (p.getLength() * along);
                    g.setColour (skc::spark);
                    g.fillEllipse (bead.x - 2.0f, bead.y - 2.0f, 4.0f, 4.0f);
                }
            }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (proc.isLearning()) { proc.cancelLearn(); repaint(); return; }
            const int i = rowAt (e.position);
            if (i < 0) return;
            const auto& l = proc.linked()[(size_t) i];
            const int sel = shared != nullptr ? shared->sel : 0;
            juce::PopupMenu m;
            m.addSectionHeader ("Thread " + juce::String (kSourceNames[sel]) + " to " + l.title());
            for (int k = 0; k < (int) l.params.size(); ++k) m.addItem (k + 1, l.params[(size_t) k].second);
            const uint64_t id = l.id;
            juce::Component::SafePointer<LinkedPanel> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, id, sel] (int r)
            {
                if (safe == nullptr || r <= 0) return;
                if (auto* lk = safe->proc.findLinked (id))
                    if (r - 1 < (int) lk->params.size()) safe->proc.addThread (sel, id, lk->params[(size_t) (r - 1)].first);
                safe->repaint();
            });
        }
        void mouseMove (const juce::MouseEvent& e) override { const int h = rowAt (e.position); if (h != hover) { hover = h; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { first += w.deltaY < 0 ? 1 : -1; repaint(); }
    private:
        juce::Rectangle<float> rowRect (int i) const { return { 68.0f, (float) (kHead + i * kRowH), (float) getWidth() - 74.0f, (float) kRowH - 4.0f }; }
        int rowAt (juce::Point<float> p) const
        {
            const int visible = (getHeight() - kHead) / kRowH;
            for (int i = 0; i < visible; ++i)
                if (rowRect (i).contains (p) && first + i < (int) proc.linked().size()) return first + i;
            return -1;
        }
        PuppeteerProcessor& proc;
        mutable int first = 0;
        int hover = -1;
    };

    // ---- card I: eight macro dials
    class MacroPad : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit MacroPad (PuppeteerProcessor& p) : proc (p)
        {
            setTooltip ("Eight macros. Drag up and down; double-click for zero; click to choose one (its threads show on THE THREADS).");
        }
        juce::Rectangle<float> cell (int m) const
        {
            const float w = (float) getWidth() / 4.0f, h = (float) getHeight() / 2.0f;
            return { (float) (m % 4) * w, (float) (m / 4) * h, w, h };
        }
        void paint (juce::Graphics& g) override
        {
            for (int m = 0; m < 8; ++m)
            {
                const auto r = cell (m).reduced (2.0f);
                const auto c = juce::Point<float> (r.getCentreX(), r.getY() + 26.0f);
                const float R = juce::jmin (r.getWidth() * 0.5f - 3.0f, 17.0f);
                const float v = proc.getParam (pMacro1 + m) / 100.0f;
                const bool on = shared != nullptr && shared->sel == srcMacro + m;
                const float a0 = -2.4f, a1 = 2.4f;
                juce::Path bgp; bgp.addCentredArc (c.x, c.y, R, R, 0.0f, a0, a1, true);
                g.setColour (skc::line);
                g.strokePath (bgp, juce::PathStrokeType (2.0f));
                juce::Path vp; vp.addCentredArc (c.x, c.y, R, R, 0.0f, a0, a0 + (a1 - a0) * v, true);
                g.setColour (on ? gold() : gold().withAlpha (0.7f));
                g.strokePath (vp, juce::PathStrokeType (3.0f));
                g.setColour (on ? skc::text : skc::dim);
                g.setFont (skc::sans (10.5f, true));
                g.drawText (juce::String (m + 1), juce::Rectangle<float> (c.x - 10.0f, c.y - 7.0f, 20.0f, 14.0f), juce::Justification::centred, false);
                g.setFont (skc::sans (9.5f));
                g.drawText (juce::String ((int) std::lround (v * 100.0f)) + "%", juce::Rectangle<float> (r.getX(), c.y + R + 3.0f, r.getWidth(), 12.0f), juce::Justification::centred, false);
                const int n = threadCount (proc, srcMacro + m);
                if (n > 0)
                {
                    g.setColour (gold());
                    g.drawText (juce::String (n) + (n == 1 ? " thread" : " thr."), juce::Rectangle<float> (r.getX(), c.y + R + 15.0f, r.getWidth(), 12.0f), juce::Justification::centred, false);
                }
            }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            drag = -1;
            for (int m = 0; m < 8; ++m) if (cell (m).contains (e.position)) drag = m;
            if (drag < 0) return;
            if (shared != nullptr && shared->select) shared->select (srcMacro + drag);
            start = proc.getParam (pMacro1 + drag);
            if (auto* p = param()) p->beginChangeGesture();
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            auto* p = param();
            if (p == nullptr) return;
            const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
            const float nv = juce::jlimit (0.0f, 100.0f, start - (float) e.getDistanceFromDragStartY() * 0.6f * fine);
            p->setValueNotifyingHost (p->convertTo0to1 (nv));
            repaint();
        }
        void mouseUp (const juce::MouseEvent&) override { if (auto* p = param()) p->endChangeGesture(); drag = -1; }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            for (int m = 0; m < 8; ++m) if (cell (m).contains (e.position)) proc.setParamFromUi (pMacro1 + m, 0.0f);
            repaint();
        }
    private:
        juce::RangedAudioParameter* param() const { return drag >= 0 ? proc.state->getParameter (proc.info (pMacro1 + drag).id) : nullptr; }
        PuppeteerProcessor& proc;
        int drag = -1;
        float start = 0.0f;
    };

    // ---- card II: the threads of the chosen source, LINK and ADD
    class ThreadList : public juce::Component
    {
    public:
        explicit ThreadList (PuppeteerProcessor& p) : proc (p), link ("LINK"), add ("ADD...")
        {
            link.setTooltip ("Click, then move any control in any linked plugin: a thread from the chosen source to it.");
            add.setTooltip ("Choose a linked plugin and one of its parameters for a thread from the chosen source.");
            link.onClick = [this] { if (proc.isLearning()) proc.cancelLearn(); else proc.startLearn (sel()); repaint(); };
            add.onClick = [this] { addMenu(); };
            addAndMakeVisible (link);
            addAndMakeVisible (add);
        }
        static constexpr int kRowH = 34;
        void resized() override
        {
            const int w = (getWidth() - 6) / 2;
            link.setBounds (0, getHeight() - 26, w, 26);
            add.setBounds (w + 6, getHeight() - 26, getWidth() - w - 6, 26);
        }
        void paint (juce::Graphics& g) override
        {
            link.setToggleState (proc.isLearning(), juce::dontSendNotification);
            const auto idx = rows();
            const int visible = (getHeight() - 30) / kRowH;
            first = juce::jlimit (0, juce::jmax (0, (int) idx.size() - visible), first);
            if (idx.empty())
            {
                g.setColour (skc::dim);
                g.setFont (skc::sans (10.5f));
                g.drawFittedText ("No threads from " + juce::String (kSourceNames[sel()]) + " yet: LINK, then move a control in a linked plugin, or ADD.",
                                  juce::Rectangle<int> (2, 4, getWidth() - 4, getHeight() - 40), juce::Justification::topLeft, 6, 0.9f);
                return;
            }
            for (int i = 0; i < visible && first + i < (int) idx.size(); ++i)
            {
                const int ti = idx[(size_t) (first + i)];
                const auto& t = proc.threads()[(size_t) ti];
                const auto r = juce::Rectangle<float> (0.0f, (float) (i * kRowH), (float) getWidth(), (float) kRowH - 3.0f);
                const bool liveT = proc.threadLive (t);
                g.setColour (skc::panel);
                g.fillRoundedRectangle (r, 2.5f);
                g.setColour (skc::border);
                g.drawRoundedRectangle (r.reduced (0.5f), 2.5f, 1.0f);
                g.setColour (liveT ? skc::text : skc::dim);
                g.setFont (skc::sans (10.5f, true));
                g.drawFittedText (proc.threadTitle (t), juce::Rectangle<int> (4, (int) r.getY() + 1, getWidth() - 50, 13), juce::Justification::centredLeft, 1, 0.7f);
                g.setFont (skc::sans (9.0f));
                g.setColour (skc::dim);
                g.drawFittedText (proc.threadPlace (t), juce::Rectangle<int> (4, (int) r.getY() + 13, getWidth() - 20, 10), juce::Justification::centredLeft, 1, 0.7f);
                // the amount: a bar from the middle; the phase for LFOs and steps
                drawBar (g, juce::Rectangle<float> (4.0f, r.getBottom() - 7.0f, (float) getWidth() - 24.0f, 4.0f), t.amount, true, gold());
                g.setColour (gold());
                g.setFont (skc::sans (9.5f, true));
                juce::String txt = juce::String ((int) std::lround (t.amount * 100.0f)) + "%";
                if (isPeriodic (t.src) && t.phase != 0.0f) txt << " " << juce::String ((int) std::lround (t.phase * 360.0f)) << juce::String::fromUTF8 ("\xc2\xb0");
                g.drawText (txt, juce::Rectangle<int> (getWidth() - 62, (int) r.getY() + 1, 46, 13), juce::Justification::centredRight, false);
                // the X
                const auto x = closeRect (i);
                g.setColour (skc::dim);
                g.drawLine (x.getX() + 3, x.getY() + 3, x.getRight() - 3, x.getBottom() - 3, 1.2f);
                g.drawLine (x.getRight() - 3, x.getY() + 3, x.getX() + 3, x.getBottom() - 3, 1.2f);
            }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            dragRow = -1;
            const auto idx = rows();
            const int i = e.y / kRowH;
            if (e.y >= getHeight() - 30 || first + i >= (int) idx.size()) return;
            const int ti = idx[(size_t) (first + i)];
            if (closeRect (i).contains (e.position)) { proc.removeThread (ti); repaint(); return; }
            if (e.mods.isPopupMenu())
            {
                juce::PopupMenu m;
                m.addItem (1, "Remove this thread");
                m.addItem (2, "Amount 100 %");
                m.addItem (3, "Amount -100 %");
                m.addItem (4, "Invert");
                juce::Component::SafePointer<ThreadList> safe (this);
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, ti] (int r)
                {
                    if (safe == nullptr) return;
                    auto& P = safe->proc;
                    if (r == 1) P.removeThread (ti);
                    else if (r == 2) P.setAmount (ti, 1.0f);
                    else if (r == 3) P.setAmount (ti, -1.0f);
                    else if (r == 4 && ti < (int) P.threads().size()) P.setAmount (ti, -P.threads()[(size_t) ti].amount);
                    safe->repaint();
                });
                return;
            }
            dragRow = ti;
            phaseDrag = e.mods.isAltDown() && isPeriodic (proc.threads()[(size_t) ti].src);
            startV = phaseDrag ? proc.threads()[(size_t) ti].phase : proc.threads()[(size_t) ti].amount;
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! juce::isPositiveAndBelow (dragRow, (int) proc.threads().size())) return;
            const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
            const float d = (float) e.getDistanceFromDragStartX() / (float) juce::jmax (40, getWidth() - 24) * 2.0f * fine;
            if (phaseDrag) proc.setPhase (dragRow, startV + d * 0.5f);
            else proc.setAmount (dragRow, startV + d);
            repaint();
        }
        void mouseUp (const juce::MouseEvent&) override { dragRow = -1; }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            const auto idx = rows();
            const int i = e.y / kRowH;
            if (first + i < (int) idx.size()) { proc.setAmount (idx[(size_t) (first + i)], 0.25f); proc.setPhase (idx[(size_t) (first + i)], 0.0f); }
            repaint();
        }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { first += w.deltaY < 0 ? 1 : -1; repaint(); }

    private:
        int sel() const { return shared != nullptr ? shared->sel : 0; }
        std::vector<int> rows() const
        {
            std::vector<int> v;
            for (int i = 0; i < (int) proc.threads().size(); ++i) if (proc.threads()[(size_t) i].src == sel()) v.push_back (i);
            return v;
        }
        juce::Rectangle<float> closeRect (int i) const { return { (float) getWidth() - 15.0f, (float) (i * kRowH) + 2.0f, 13.0f, 13.0f }; }
        void addMenu()
        {
            const auto& L = proc.linked();
            juce::PopupMenu m;
            if (L.empty()) m.addItem (-1, "No linked plugins (load Slumber or Aether)", false);
            std::vector<std::pair<uint64_t, juce::String>> items;
            for (auto& l : L)
            {
                juce::PopupMenu sub;
                for (auto& p : l.params) { items.push_back ({ l.id, p.first }); sub.addItem ((int) items.size(), p.second); }
                m.addSubMenu (l.title(), sub);
            }
            const int src = sel();
            juce::Component::SafePointer<ThreadList> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&add), [safe, items, src] (int r)
            {
                if (safe == nullptr || r <= 0 || r > (int) items.size()) return;
                safe->proc.addThread (src, items[(size_t) (r - 1)].first, items[(size_t) (r - 1)].second);
                safe->repaint();
            });
        }
        PuppeteerProcessor& proc;
        sk::ui::TextButton link, add;
        mutable int first = 0;
        int dragRow = -1;
        bool phaseDrag = false;
        float startV = 0.0f;
    };

    // the step sequencer's bars: drag across them to draw (double-click a bar for 0)
    class StepBars : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        StepBars (PuppeteerProcessor& p, int which) : proc (p), k (which)
        {
            setTooltip ("Drag across the bars to draw the steps (-100..100 %). Double-click a bar for 0. The lit bar is the step playing now.");
        }
        void paint (juce::Graphics& g) override
        {
            const int len = (int) std::lround (proc.getParam (stepP (k, sLen)));
            const float w = (float) getWidth() / 16.0f, mid = (float) getHeight() * 0.5f;
            const float pos = shared != nullptr && shared->have ? shared->v.stepPos[k] : -1.0f;
            const int playing = pos >= 0.0f ? juce::jlimit (0, len - 1, (int) (pos * (float) len)) : -1;
            g.setColour (skc::bg.withAlpha (0.6f));
            g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);
            g.setColour (skc::line);
            g.drawHorizontalLine ((int) mid, 0.0f, (float) getWidth());
            for (int s = 0; s < 16; ++s)
            {
                const float v = proc.getParam (stepP (k, s)) / 100.0f;
                const auto col = s >= len ? skc::line : (s == playing ? skc::spark : gold());
                const float y0 = mid, y1 = mid - v * (mid - 3.0f);
                g.setColour (col.withAlpha (s >= len ? 0.5f : 0.9f));
                g.fillRect (juce::Rectangle<float>::leftTopRightBottom ((float) s * w + 2.0f, juce::jmin (y0, y1), (float) (s + 1) * w - 2.0f, juce::jmax (y0, y1) + 1.0f));
            }
        }
        void mouseDown (const juce::MouseEvent& e) override { last = -1; draw (e); }
        void mouseDrag (const juce::MouseEvent& e) override { draw (e); }
        void mouseUp (const juce::MouseEvent&) override { endAll(); }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            const int s = juce::jlimit (0, 15, (int) (e.position.x / ((float) getWidth() / 16.0f)));
            proc.setParamFromUi (stepP (k, s), 0.0f);
            repaint();
        }
    private:
        void draw (const juce::MouseEvent& e)
        {
            const int s = juce::jlimit (0, 15, (int) (e.position.x / ((float) getWidth() / 16.0f)));
            const float mid = (float) getHeight() * 0.5f;
            const float v = juce::jlimit (-100.0f, 100.0f, std::round ((mid - e.position.y) / (mid - 3.0f) * 100.0f));
            if (auto* p = proc.state->getParameter (proc.info (stepP (k, s)).id))
            {
                if (! open[(size_t) s]) { p->beginChangeGesture(); open[(size_t) s] = true; }
                p->setValueNotifyingHost (p->convertTo0to1 (v));
            }
            last = s;
            repaint();
        }
        void endAll()
        {
            for (int s = 0; s < 16; ++s)
                if (open[(size_t) s]) { if (auto* p = proc.state->getParameter (proc.info (stepP (k, s)).id)) p->endChangeGesture(); open[(size_t) s] = false; }
        }
        PuppeteerProcessor& proc;
        int k, last = -1;
        std::array<bool, 16> open {};
    };

    // a short trace of the chosen source
    class Scope : public juce::Component
    {
    public:
        explicit Scope (PuppeteerProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setColour (skc::bg.withAlpha (0.6f));
            g.fillRoundedRectangle (b, 3.0f);
            if (shared == nullptr) return;
            const int s = shared->sel;
            std::array<float, kNumParams> prm {};
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = proc.getParam (i);
            const bool bi = sourceBipolar (s, prm.data());
            const float mid = bi ? b.getCentreY() : b.getBottom() - 3.0f, amp = bi ? b.getHeight() * 0.5f - 3.0f : b.getHeight() - 6.0f;
            g.setColour (skc::line);
            g.drawHorizontalLine ((int) mid, b.getX(), b.getRight());
            juce::Path p;
            for (int i = 0; i < Shared::kHist; ++i)
            {
                const float v = shared->hist[s][(shared->pos + i) % Shared::kHist];
                const float x = b.getX() + b.getWidth() * (float) i / (float) (Shared::kHist - 1), y = mid - juce::jlimit (-1.0f, 1.0f, v) * amp;
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            g.setColour (gold());
            g.strokePath (p, juce::PathStrokeType (1.4f));
            g.setColour (skc::text);
            g.setFont (skc::sans (10.5f, true));
            g.drawText (juce::String (kSourceNames[s]).toUpperCase() + (bi ? "  -1..1" : "  0..1"), b.reduced (6.0f, 2.0f).toNearestInt(), juce::Justification::topLeft, false);
            g.setColour (gold());
            g.drawText (juce::String (valueOf (s), 2), b.reduced (6.0f, 2.0f).toNearestInt(), juce::Justification::topRight, false);
        }
    private:
        PuppeteerProcessor& proc;
    };

    // ---- the big card: the chosen source's settings
    class SourceCard : public juce::Component, private juce::Timer
    {
    public:
        explicit SourceCard (PuppeteerProcessor& p) : proc (p), scope (p)
        {
            addAndMakeVisible (scope);
            for (int s = 0; s < kNumSources; ++s) panes.push_back (makePane (s));
            for (auto& pn : panes) addChildComponent (*pn);
            startTimerHz (8);
        }
        void show (int s)
        {
            cur = juce::jlimit (0, kNumSources - 1, s);
            for (int i = 0; i < (int) panes.size(); ++i) panes[(size_t) i]->setVisible (i == cur);
            const bool steps = cur >= srcSteps && cur < srcSteps + 2;
            scope.setVisible (! steps);
            resized();
            repaint();
        }
        void resized() override
        {
            const bool steps = cur >= srcSteps && cur < srcSteps + 2;
            scope.setBounds (0, 0, getWidth(), 40);
            for (auto& pn : panes) pn->setBounds (0, steps ? 0 : 46, getWidth(), getHeight() - (steps ? 0 : 46));
        }
        void repaintScope() { if (scope.isVisible()) scope.repaint(); for (auto* sb : bars) if (sb->isShowing()) sb->repaint(); }

    private:
        struct Pane : public juce::Component
        {
            Pane (sk::SkProcessorBase& p) : left (p, 30), right (p, 30) { addAndMakeVisible (left); addAndMakeVisible (right); }
            void resized() override
            {
                int y = 0;
                if (top != nullptr) { top->setBounds (0, 0, getWidth(), topH); y = topH + 6; }
                const int cw = (getWidth() - 13) / 2;
                left.setBounds (0, y, cw, getHeight() - y);
                right.setBounds (cw + 13, y, getWidth() - cw - 13, getHeight() - y);
            }
            void setTop (std::unique_ptr<juce::Component> c, int h) { top = std::move (c); topH = h; addAndMakeVisible (*top); }
            Stack left, right;
            std::unique_ptr<juce::Component> top;
            int topH = 0;
            std::vector<std::pair<sk::ui::Row*, int>> dimRate, dimDiv;   // dimmed while Sync is on / off (the sync parameter)
        };

        std::unique_ptr<Pane> makePane (int s)
        {
            auto p = std::make_unique<Pane> (proc);
            if (s < srcLfo)
            {
                auto k = std::make_unique<sk::ui::Knob> (proc, pMacro1 + (s - srcMacro), kSourceNames[s]);
                p->setTop (std::move (k), 88);
                p->left.note ("Turn it here, on THE HANDS, or automate it in the host: every thread moves with it.");
            }
            else if (s < srcSteps)
            {
                const int k = s - srcLfo;
                p->left.stepper (lfoP (k, lShape), "Shape");
                p->left.stepper (lfoP (k, lPolar), "Polarity");
                p->left.toggle (lfoP (k, lSync), "Sync to the host");
                p->dimRate.push_back ({ p->right.slider (lfoP (k, lRate), "Rate"), lfoP (k, lSync) });
                p->right.stepper (lfoP (k, lDiv), "Division");
                p->right.slider (lfoP (k, lPhase), "Phase");
            }
            else if (s < srcFollower)
            {
                const int k = s - srcSteps;
                auto sb = std::make_unique<StepBars> (proc, k);
                bars.push_back (sb.get());
                p->setTop (std::move (sb), 64);
                p->left.slider (stepP (k, sLen), "Length");
                p->left.slider (stepP (k, sGlide), "Glide");
                p->right.toggle (stepP (k, sSync), "Sync to the host");
                p->dimRate.push_back ({ p->right.slider (stepP (k, sRate), "Steps / second"), stepP (k, sSync) });
                p->right.stepper (stepP (k, sDiv), "Step length");
            }
            else if (s == srcFollower)
            {
                p->left.slider (pFolAtk, "Attack");
                p->left.slider (pFolRel, "Release");
                p->right.slider (pFolGain, "Gain");
                p->right.note ("Follows Puppeteer's own input: put it on the track whose level should drive the others.");
            }
            else if (s == srcTransient)
            {
                p->left.slider (pHitSens, "Sensitivity");
                p->left.slider (pHitAtk, "Attack");
                p->right.slider (pHitDecay, "Decay");
                p->right.note ("An envelope fired by each hit in Puppeteer's input.");
            }
            else if (s < srcChaos)
            {
                const int k = s - srcRandom;
                p->left.stepper (rndP (k, rMode), "Mode");
                p->left.toggle (rndP (k, rSync), "Sync to the host");
                p->dimRate.push_back ({ p->right.slider (rndP (k, rRate), "Rate"), rndP (k, rSync) });
                p->right.stepper (rndP (k, rDiv), "Division");
                p->right.slider (rndP (k, rSmooth), "Smooth");
            }
            else if (s == srcChaos)
            {
                p->left.stepper (pChType, "Attractor");
                p->left.slider (pChSpeed, "Speed");
                p->right.slider (pChChar, "Character");
                p->right.slider (pChSmooth, "Smooth");
            }
            else if (s < srcListen)
            {
                const int k = s - srcMath;
                p->left.stepper (mathP (k, xOp), "Operation");
                p->left.stepper (mathP (k, xA), "A");
                p->right.stepper (mathP (k, xB), "B");
                p->right.slider (mathP (k, xAmt), "Amount");
            }
            else
            {
                const int k = s - srcListen;
                auto* b = p->left.button ("CHOOSE...", [this, k] { chooseEar (k); });
                b->setTooltip ("Choose a signal one of the linked plugins publishes (its levels, and its own: Slumber's echo and fog, Aether's pitch and hits).");
                earButtons[(size_t) k] = b;
                p->left.note ("A signal from a linked plugin, as a source: one plugin's sound moves another's settings.");
            }
            return p;
        }

        void chooseEar (int k)
        {
            juce::PopupMenu m;
            std::vector<std::pair<uint64_t, juce::String>> items;
            m.addItem (1000, "None");
            for (auto& l : proc.linked())
            {
                juce::PopupMenu sub;
                for (auto& sname : l.signals) { items.push_back ({ l.id, sname }); sub.addItem ((int) items.size(), sname); }
                m.addSubMenu (l.title(), sub);
            }
            juce::Component::SafePointer<SourceCard> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (earButtons[(size_t) k]), [safe, items, k] (int r)
            {
                if (safe == nullptr || r <= 0) return;
                if (r == 1000) safe->proc.setEar (k, 0, {});
                else if (r <= (int) items.size()) safe->proc.setEar (k, items[(size_t) (r - 1)].first, items[(size_t) (r - 1)].second);
                safe->timerCallback();
            });
        }

        void timerCallback() override
        {
            for (auto& pn : panes)
                for (auto& d : pn->dimRate)
                    d.first->setDimmed (proc.getParam (d.second) > 0.5f, "synced");
            for (int k = 0; k < 4; ++k)
                if (auto* b = earButtons[(size_t) k])
                {
                    const auto& e = proc.ear (k);
                    juce::String t = "CHOOSE...";
                    if (e.target != 0)
                    {
                        auto* l = proc.findLinked (e.target);
                        t = (l != nullptr ? l->plugin : juce::String ("not loaded")) + ": " + e.signal;
                    }
                    if (b->getButtonText() != t) b->setButtonText (t);
                }
        }

        PuppeteerProcessor& proc;
        Scope scope;
        std::vector<std::unique_ptr<Pane>> panes;
        std::vector<StepBars*> bars;
        std::array<sk::ui::TextButton*, 4> earButtons {};
        int cur = 0;
    };

    // the gear's pop-up
    class Extras : public juce::Component
    {
    public:
        explicit Extras (sk::SkProcessorBase& p)
            : note ("Puppeteer passes its sound through untouched. Its threads move the linked plugins' settings on top of where you set them "
                    "(your host's automation is never changed). Synced LFOs and steps are worked out in each plugin from its own transport, "
                    "so they stay in step exactly; the other sources follow within a few milliseconds.")
        {
            lock = std::make_unique<sk::ui::ToggleRow> (p, p.lockParam(), "Lock Randomness (repeatable)");
            reseed = std::make_unique<sk::ui::TextButton> ("RESEED");
            reseed->onClick = [&p] { p.reroll(); };
            reseed->setTooltip ("A new seed for the random LFO shapes, the Randoms and New Each Play.");
            lock->setBounds (14, 30, 272, 22);
            reseed->setBounds (14, 60, 272, 28);
            addAndMakeVisible (*lock);
            addAndMakeVisible (*reseed);
            const int nh = note.heightFor (272);
            note.setBounds (14, 98, 272, nh);
            addAndMakeVisible (note);
            setSize (300, 98 + nh + 12);
        }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::panel);
            g.setColour (gold());
            g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.15f));
            g.drawText ("PUPPETEER", 14, 8, 272, 16, juce::Justification::centredLeft, false);
        }
    private:
        std::unique_ptr<sk::ui::ToggleRow> lock;
        std::unique_ptr<sk::ui::TextButton> reseed;
        sk::ui::Note note;
    };
}

//==============================================================================
juce::AudioProcessorEditor* PuppeteerTraits::createEditor (sk::SkProcessorBase& p)
{
    puppeteerPalette();
    return sk::ui::makeEditor<PuppeteerEditor> (static_cast<PuppeteerProcessor&> (p));
}

namespace { std::unique_ptr<Shared> sharedStore; }

void PuppeteerMap::tick()
{
    if (shared == nullptr) return;
    shared->have = typed.copyView (shared->v) || shared->have;
    for (int s = 0; s < kNumSources; ++s) shared->hist[s][shared->pos] = shared->v.value[s];
    shared->pos = (shared->pos + 1) % Shared::kHist;
    if (onTick) onTick();
}

void PuppeteerMap::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    // a velvet stage: dark, a little crimson at the foot, faint strings hanging from the top
    juce::ColourGradient grad (skc::mapBg.brighter (0.05f), b.getCentreX(), b.getY(), skc::mapBg.interpolatedWith (crimson(), 0.12f), b.getCentreX(), b.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (gold().withAlpha (0.06f));
    for (int i = 0; i < 14; ++i)
    {
        const float x = 360.0f + (float) i * 36.0f + 6.0f * std::sin ((float) i * 1.7f);
        g.drawLine (x, 0.0f, x + 3.0f * std::sin ((float) time * 0.6f + (float) i), b.getBottom(), 0.6f);
    }
}

//==============================================================================
PuppeteerEditor::PuppeteerEditor (PuppeteerProcessor& p)
    : Editor (p, { "Puppet", "eer", "one hand, many strings",
                   "PUPPETEER", "MODULATION", { "PUPPETEER" }, sk::ui::Emblem::circles, 3, "BOOK IV", 4, 5 }),
      typed (p), map (p)
{
    sharedStore = std::make_unique<Shared>();
    shared = sharedStore.get();
    sel = juce::jlimit (0, kNumSources - 1, (int) p.apvts.state.getProperty ("selSource", 0));
    shared->sel = sel;
    shared->select = [this] (int s) { select (s); };

    setMap (map);
    grid  = plate (std::make_unique<pptui::SourceGrid> (typed), { 12, 10, 300, 192 });
    panel = plate (std::make_unique<pptui::LinkedPanel> (typed), { 312, 10, 506, 192 });   // its rows start 68 px in: the threads run in the gap
    grid->toFront (false);
    {
        auto* gr = plate (std::make_unique<Gear>(), { 826, 14, 22, 22 });
        gr->setTooltip ("More: Lock Randomness, RESEED, and how the link works.");
        gr->onClick = [this] { openExtras(); };
        gear = gr;
    }
    map.onTick = [this]
    {
        if (grid != nullptr) grid->repaint();
        if (panel != nullptr) panel->repaint();
        if (card != nullptr) card->repaintScope();
        if (macros != nullptr) macros->repaint();
        if (threads != nullptr && typed.isLearning() != wasLearning) { wasLearning = typed.isLearning(); threads->repaint(); }
        if (threads != nullptr && (int) typed.threads().size() != lastThreads) { lastThreads = (int) typed.threads().size(); threads->repaint(); }
    };

    // ---- the cards: three small, one big
    auto art = [] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([which] (juce::Graphics& g, juce::Rectangle<float> box)
        {
            const auto c = box.getCentre();
            g.setColour (gold().withAlpha (0.8f));
            if (which == 0)
            {
                // a hand on the control bar
                g.drawLine (c.x - 26, c.y - 6, c.x + 26, c.y - 6, 2.0f);
                g.drawLine (c.x, c.y - 16, c.x, c.y + 12, 2.0f);
                for (int i = 0; i < 4; ++i) g.drawLine (c.x - 18 + i * 12.0f, c.y - 6, c.x - 18 + i * 12.0f, c.y + 14, 0.8f);
            }
            else if (which == 1)
            {
                for (int i = 0; i < 4; ++i)
                {
                    juce::Path p; p.startNewSubPath (c.x - 30, c.y);
                    p.cubicTo (c.x - 10, c.y, c.x + 5, c.y - 14 + i * 9.0f, c.x + 30, c.y - 14 + i * 9.0f);
                    g.strokePath (p, juce::PathStrokeType (1.0f));
                }
            }
            else if (which == 2)
            {
                for (int i = 0; i < 3; ++i) g.drawEllipse (c.x - 6 - i * 8.0f, c.y - 6 - i * 4.0f, 12 + i * 16.0f, 12 + i * 8.0f, 1.0f);
            }
            else
            {
                juce::Path p;
                for (int i = 0; i <= 60; ++i) { const float x = c.x - 60 + i * 2.0f, y = c.y + 10.0f * std::sin ((float) i * 0.3f) * std::sin ((float) i * 0.07f); if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); }
                g.strokePath (p, juce::PathStrokeType (1.2f));
            }
        });
    };

    wideCard (0, "THE HANDS", "eight macros", art (0));
    macros = custom (0, std::make_unique<pptui::MacroPad> (typed), 181);

    wideCard (0, "THE THREADS", "where the source goes", art (1));
    threads = custom (0, std::make_unique<pptui::ThreadList> (typed), 181);

    wideCard (0, "THE EARS", "what Puppeteer hears", art (2));
    {
        auto st = std::make_unique<Stack> (typed, 30);
        st->slider (pFolAtk, "Follow Attack");
        st->slider (pFolRel, "Follow Release");
        st->slider (pFolGain, "Follow Gain");
        st->slider (pHitSens, "Hit Sensitivity");
        st->slider (pHitAtk, "Hit Attack");
        st->slider (pHitDecay, "Hit Decay");
        custom (0, std::move (st), 181);
    }

    wideCard (0, "THE SOURCE", "the chosen one's settings", art (3), 2);
    card = custom (0, std::make_unique<pptui::SourceCard> (typed), 184);

    finish();
    select (sel);
}

PuppeteerEditor::~PuppeteerEditor()
{
    map.onTick = nullptr;
    shared = nullptr;
    sharedStore.reset();
}

void PuppeteerEditor::select (int s)
{
    sel = juce::jlimit (0, kNumSources - 1, s);
    if (shared != nullptr) shared->sel = sel;
    typed.apvts.state.setProperty ("selSource", sel, nullptr);
    if (card != nullptr) card->show (sel);
    if (panel != nullptr && grid != nullptr)
    {
        const auto r = grid->chip (sel);
        panel->sourceX = (float) (grid->getRight() - panel->getX());   // the grid's right edge, at the chosen chip's row
        panel->sourceY = (float) (grid->getY() - panel->getY()) + r.getCentreY();
        panel->repaint();
    }
    if (grid != nullptr) grid->repaint();
    if (threads != nullptr) threads->repaint();
    if (macros != nullptr) macros->repaint();
    repaint (20, kPosterY + 26, 860, 46);
}

void PuppeteerEditor::openExtras()
{
    if (gear == nullptr) return;
    juce::CallOutBox::launchAsynchronously (std::make_unique<pptui::Extras> (proc), getLocalArea (gear, gear->getLocalBounds()), this);
}

void PuppeteerEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("LINKED");  values.add (juce::String ((int) typed.linked().size()));
    labels.add ("THREADS"); values.add (juce::String ((int) typed.threads().size()));
    rightLabel = "SOURCE";
    rightValue = kSourceNames[sel];
}
