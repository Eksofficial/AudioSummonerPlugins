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
        std::function<void (int, uint64_t, int)> openPicker;   // source, target (0 = choose), ear (-1 = a parameter)
        std::function<void (int, juce::Component*, juce::Point<float>)> openThreadMenu;   // thread, where it was clicked
        // 1.1.0: the attractor's trail, the steps' afterglow, the beat (host's, or a free count while stopped)
        static constexpr int kTrail = 90;
        float chaosX[kTrail] {}, chaosY[kTrail] {};
        int cpos = 0, cfill = 0;
        float stepGlow[2][16] {};
        double beat = 0.0;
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
    // 1.1.0: the living pictures. Synth-style displays (a line with a soft glow, the area under it fading to the floor,
    // a bright head running it, an afterglow), with a little of the cult in them: sigils, candles, embers, a blood-red pulse.
    double nowSec() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }
    juce::Colour flameCol() { return juce::Colour (0xffff9a3c); }

    bool srcBipolar (const sk::SkProcessorBase& p, int s)
    {
        std::array<float, kNumParams> a {};
        for (int i = 0; i < kNumParams; ++i) a[(size_t) i] = p.getParam (i);
        return sourceBipolar (s, a.data());
    }

    void glowStroke (juce::Graphics& g, const juce::Path& p, juce::Colour c, float w, float glow = 1.0f)
    {
        if (glow > 0.0f)
        {
            g.setColour (c.withMultipliedAlpha (0.10f * glow));
            g.strokePath (p, juce::PathStrokeType (w * 5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (c.withMultipliedAlpha (0.24f * glow));
            g.strokePath (p, juce::PathStrokeType (w * 2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void glowDot (juce::Graphics& g, juce::Point<float> p, float r, juce::Colour c, float alpha = 1.0f)
    {
        g.setColour (c.withAlpha (0.14f * alpha));
        g.fillEllipse (p.x - r * 3.0f, p.y - r * 3.0f, r * 6.0f, r * 6.0f);
        g.setColour (c.withAlpha (0.35f * alpha));
        g.fillEllipse (p.x - r * 1.8f, p.y - r * 1.8f, r * 3.6f, r * 3.6f);
        g.setColour (skc::spark.withAlpha (alpha));
        g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
    }

    // a votive candle: wax, and a flame that flickers; lit = 0..1
    void candle (juce::Graphics& g, float x, float baseY, float h, float lit, float seed)
    {
        const float t = (float) nowSec();
        const float flick = 0.85f + 0.15f * std::sin (t * 13.0f + seed * 7.0f) * std::sin (t * 7.3f + seed);
        const float fh = h * (0.4f + 0.6f * lit) * flick, w = h * 0.30f;
        g.setColour (skc::text.withAlpha (0.18f + 0.2f * lit));
        g.fillRect (x - w * 0.55f, baseY, w * 1.1f, h * 0.45f);
        if (lit > 0.05f)
        {
            g.setColour (flameCol().withAlpha (0.16f * lit));
            g.fillEllipse (x - h, baseY - fh - h * 0.35f, h * 2.0f, h * 1.7f);
        }
        juce::Path p;
        p.startNewSubPath (x, baseY - fh);
        p.cubicTo (x + w, baseY - fh * 0.45f, x + w * 0.8f, baseY, x, baseY);
        p.cubicTo (x - w * 0.8f, baseY, x - w, baseY - fh * 0.45f, x, baseY - fh);
        g.setColour (crimson().interpolatedWith (flameCol(), 0.4f * lit).withAlpha (0.30f + 0.65f * lit));
        g.fillPath (p);
        g.setColour (skc::spark.withAlpha (0.15f + 0.85f * lit));
        g.fillPath (p, juce::AffineTransform::scale (0.45f, 0.5f, x, baseY));
    }

    // a source's picture in a box: the line, the area under it down to its floor, and where it is now
    struct Picture { juce::Path line, fill; juce::Point<float> head; bool ok = false; };
    Picture picture (int s, juce::Rectangle<float> r, bool bipolar, int histN)
    {
        Picture P;
        if (shared == nullptr || ! shared->have) return P;
        const float mid = r.getCentreY(), amp = r.getHeight() * 0.5f, floorY = bipolar ? mid : r.getBottom();
        auto Y = [&] (float v) { return bipolar ? mid - juce::jlimit (-1.0f, 1.0f, v) * amp : r.getBottom() - juce::jlimit (0.0f, 1.0f, v) * r.getHeight(); };
        if (isPeriodic (s))
        {
            const int k = s - srcLfo;
            const auto& d = shared->v.defs[k];
            const double cyc = shared->v.cyc[k], n = std::floor (cyc);
            const int N = d.kind == 2 ? 128 : 72;
            for (int i = 0; i <= N; ++i)
            {
                const double u = (double) i / (double) N;
                const juce::Point<float> pt (r.getX() + (float) u * r.getWidth(), Y (sk::link::evalPeriodic (d, n + u * 0.9999)));
                if (i == 0) P.line.startNewSubPath (pt); else P.line.lineTo (pt);
            }
            P.head = { r.getX() + (float) (cyc - n) * r.getWidth(), Y (sk::link::evalPeriodic (d, cyc)) };
        }
        else if (s == srcChaos)
        {
            const int n = shared->cfill;
            if (n < 2) return P;
            for (int i = 0; i < n; ++i)
            {
                const int j = (shared->cpos - n + i + Shared::kTrail) % Shared::kTrail;
                const juce::Point<float> pt (r.getCentreX() + juce::jlimit (-1.0f, 1.0f, shared->chaosX[j]) * r.getWidth() * 0.45f,
                                             r.getCentreY() - juce::jlimit (-1.0f, 1.0f, shared->chaosY[j]) * r.getHeight() * 0.45f);
                if (i == 0) P.line.startNewSubPath (pt); else P.line.lineTo (pt);
                P.head = pt;
            }
            P.ok = true;
            return P;   // no fill under a loop
        }
        else
        {
            histN = juce::jlimit (2, Shared::kHist, histN);
            for (int i = 0; i < histN; ++i)
            {
                const float v = shared->hist[s][(shared->pos - histN + i + 2 * Shared::kHist) % Shared::kHist];
                const juce::Point<float> pt (r.getX() + r.getWidth() * (float) i / (float) (histN - 1), Y (v));
                if (i == 0) P.line.startNewSubPath (pt); else P.line.lineTo (pt);
                P.head = pt;
            }
        }
        P.fill = P.line;
        P.fill.lineTo (r.getRight(), floorY);
        P.fill.lineTo (r.getX(), floorY);
        P.fill.closeSubPath();
        P.ok = true;
        return P;
    }

    void fillUnder (juce::Graphics& g, const Picture& P, juce::Rectangle<float> r, juce::Colour c, float a)
    {
        if (P.fill.isEmpty()) return;
        g.setGradientFill (juce::ColourGradient (c.withAlpha (a), 0.0f, r.getY(), c.withAlpha (0.0f), 0.0f, r.getBottom(), false));
        g.fillPath (P.fill);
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
            grimoire::fillBox (g, box, 3.0f);
            g.setColour (hover ? gold() : skc::border);
            grimoire::drawBox (g, box, 3.0f, 1.0f);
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
                g.setColour ((on ? gold().withAlpha (0.16f) : (s == hover ? skc::panel.brighter (0.12f) : skc::panel.withAlpha (0.88f))));
                grimoire::fillBox (g, r, 3.0f);
                if (on)
                {
                    // the chosen tile glows from within, slowly breathing
                    const float br = 0.5f + 0.5f * std::sin ((float) nowSec() * 2.2f);
                    g.setColour (gold().withAlpha (0.10f + 0.10f * br));
                    grimoire::drawBox (g, r.expanded (1.5f), 4.0f, 3.0f);
                }
                g.setColour (learning ? crimson().withAlpha (0.5f + 0.5f * pulse) : (on ? gold() : (s == hover ? skc::dim : skc::border)));
                grimoire::drawBox (g, r.reduced (0.5f), 3.0f, on || learning ? 1.6f : 1.0f);
                g.setColour (on ? skc::text : (n > 0 ? skc::text.withAlpha (0.85f) : skc::dim));
                g.setFont (skc::sans (strlen (kSourceShort[s]) > 4 ? 8.5f : 10.0f, true));
                g.drawFittedText (kSourceShort[s], r.reduced (4.0f, 2.0f).withHeight (14.0f).withTrimmedRight (10.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.6f);
                // threads: a gold bead per thread (up to 4)
                for (int k = 0; k < juce::jmin (4, n); ++k)
                {
                    g.setColour (gold());
                    g.fillEllipse (r.getRight() - 7.0f - (float) k * 5.0f, r.getY() + 5.0f, 3.5f, 3.5f);
                }
                // the source's sigil, branded faintly on its tile
                sk::sigilui::draw (g, kSourceNames[s], juce::Rectangle<float> (r.getRight() - 20.0f, r.getY() + 3.0f, 17.0f, 17.0f),
                                   (on ? crimson() : gold()).withAlpha (on ? 0.45f : 0.12f), 0.8f);
                // its living picture: the line, the light under it, the head running it
                const bool live = on || n > 0;
                const auto box = juce::Rectangle<float> (r.getX() + 4.0f, r.getBottom() - 17.0f, r.getWidth() - 8.0f, 13.0f);
                const auto pic = picture (s, box, sourceBipolar (s, paramsNow().data()), 48);
                if (pic.ok)
                {
                    const auto c = on ? juce::Colour (0xffffd27a) : (live ? gold() : skc::dim.withAlpha (0.6f));
                    fillUnder (g, pic, box, c, on ? 0.35f : (live ? 0.18f : 0.08f));
                    glowStroke (g, pic.line, c, on ? 1.2f : 1.0f, on ? 1.0f : (live ? 0.5f : 0.0f));
                    if (isPeriodic (s))
                    {
                        g.setColour (c.withAlpha (on ? 0.5f : 0.2f));
                        g.drawVerticalLine ((int) pic.head.x, box.getY(), box.getBottom());
                    }
                    glowDot (g, pic.head, on ? 1.5f : 1.1f, c, live ? 1.0f : 0.5f);
                }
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
            g.setColour (skc::panel.withAlpha (0.42f));
            grimoire::fillBox (g, getLocalBounds().toFloat().withTrimmedLeft (60.0f), 4.0f);

            // the header: what LINK waits for, or how many plugins are linked
            g.setFont (skc::sans (11.0f, true));
            juce::String head;
            juce::Colour hc = gold();
            if (! proc.linkWorks()) { head = "THE LINK COULD NOT OPEN (no shared file)"; hc = crimson(); }
            else if (proc.slot() < 0) { head = "FOUR PUPPETEERS ARE ALREADY LINKED"; hc = crimson(); }
            else if (proc.isLearning()) { head = "LINK " + juce::String (kSourceNames[proc.learnSource()]).toUpperCase() + ": MOVE A CONTROL IN ANY LINKED PLUGIN  (click to cancel)"; hc = crimson(); }
            else if (L.empty()) head = "NO PLUGINS LINKED: PUT ANY AUDIO SUMMONER PLUGIN ON A TRACK";
            else head = "LINKED PLUGINS (" + juce::String ((int) L.size()) + ")  -  click one to add a thread from " + juce::String (kSourceNames[sel]);
            g.setColour (hc);
            g.drawFittedText (head, juce::Rectangle<int> (68, 2, getWidth() - 74, kHead - 4), juce::Justification::centredLeft, 1, 0.7f);

            const int visible = (getHeight() - kHead) / kRowH;
            first = juce::jlimit (0, juce::jmax (0, (int) L.size() - visible), first);
            const float v = valueOf (sel);
            for (int i = 0; i < visible && first + i < (int) L.size(); ++i)
            {
                const auto& l = L[(size_t) (first + i)];
                const auto r = rowRect (i);
                int nAll = 0, nSel = 0;
                float amt = 0.0f;
                for (auto& th : proc.threads())
                    if (th.target == l.id) { ++nAll; if (th.src == sel) { ++nSel; amt = juce::jmax (amt, std::abs (th.amount)); } }
                g.setColour (first + i == hover ? skc::panel.brighter (0.15f) : skc::panel);
                grimoire::fillBox (g, r, 3.0f);
                g.setColour (nSel > 0 ? gold() : skc::border);
                grimoire::drawBox (g, r.reduced (0.5f), 3.0f, nSel > 0 ? 1.4f : 1.0f);
                g.setColour (l.colour.getAlpha() > 0 ? l.colour : skc::dim);
                g.fillRect (r.getX() + 3.0f, r.getY() + 5.0f, 4.0f, r.getHeight() - 10.0f);
                g.setColour (skc::text);
                g.setFont (skc::sans (11.5f, true));
                g.drawFittedText (l.title(), r.withTrimmedLeft (14.0f).withTrimmedRight (180.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
                g.setColour (skc::dim);
                g.setFont (skc::sans (10.5f));
                g.drawText (juce::String (nAll) + (nAll == 1 ? " thread" : " threads") + (nSel > 0 ? "  (" + juce::String (nSel) + " here)" : juce::String()),
                            r.withTrimmedRight (86.0f).toNearestInt(), juce::Justification::centredRight, false);

                // how hard it is pulled now: a meter from the middle, a glowing tip
                float pull = 0.0f;
                for (auto& th : proc.threads()) if (th.target == l.id) pull += th.amount * valueOf (th.src);
                pull = juce::jlimit (-1.0f, 1.0f, pull);
                const auto mb = juce::Rectangle<float> (r.getRight() - 78.0f, r.getCentreY() - 1.5f, 68.0f, 3.0f);
                g.setColour (skc::bg.withAlpha (0.8f));
                g.fillRect (mb);
                const float mx = mb.getCentreX(), tip = mx + pull * mb.getWidth() * 0.5f;
                g.setColour (gold().withAlpha (0.75f));
                g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (mx, tip), mb.getY(), juce::jmax (mx, tip), mb.getBottom()));
                g.setColour (skc::line);
                g.drawVerticalLine ((int) mx, mb.getY() - 3.0f, mb.getBottom() + 3.0f);
                if (std::abs (pull) > 0.01f) glowDot (g, { tip, mb.getCentreY() }, 1.4f, gold());

                if (nSel > 0)
                {
                    // the thread: a faint cord with a glow, sparks flowing down it toward the plugin (faster and brighter
                    // as the source moves), and a blood-red knot where it binds
                    juce::Path p;
                    const juce::Point<float> a (sourceX, sourceY), b (r.getX(), r.getCentreY());
                    p.startNewSubPath (a);
                    p.cubicTo (a.x + 30.0f, a.y, b.x - 30.0f, b.y, b.x, b.y);
                    glowStroke (g, p, gold().withAlpha (0.30f + 0.35f * amt), 0.7f + 1.2f * amt, 0.7f);
                    const float len = p.getLength(), act = std::abs (v);
                    const float tt = (float) nowSec();
                    for (int k = 0; k < 5; ++k)
                    {
                        const float u = std::fmod ((float) k / 5.0f + tt * (0.25f + 0.55f * act), 1.0f);
                        glowDot (g, p.getPointAlongPath (len * u), 0.9f + 0.6f * act, gold(), 0.35f + 0.6f * act * (0.4f + 0.6f * u));
                    }
                    const float knot = 2.6f + 2.0f * act * amt;
                    juce::Path d;
                    d.addTriangle (b.x - knot, b.y, b.x, b.y - knot, b.x + knot, b.y);
                    d.addTriangle (b.x - knot, b.y, b.x, b.y + knot, b.x + knot, b.y);
                    g.setColour (crimson().withAlpha (0.20f));
                    g.fillEllipse (b.x - knot * 2.5f, b.y - knot * 2.5f, knot * 5.0f, knot * 5.0f);
                    g.setColour (crimson().brighter (0.3f));
                    g.fillPath (d);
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
            if (shared != nullptr && shared->openPicker) shared->openPicker (sel, l.id, -1);
        }
        void mouseMove (const juce::MouseEvent& e) override { const int h = rowAt (e.position); if (h != hover) { hover = h; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (w.deltaY == 0.0f) return; first += w.deltaY < 0 ? 1 : -1; repaint(); }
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
                glowStroke (g, vp, on ? juce::Colour (0xffffd27a) : gold().withAlpha (0.8f), 3.0f, v > 0.002f ? (on ? 0.9f : 0.5f) : 0.0f);
                if (v > 0.002f)
                {
                    const float at = a0 + (a1 - a0) * v;
                    glowDot (g, { c.x + R * std::sin (at), c.y - R * std::cos (at) }, 1.6f, gold());
                }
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
                grimoire::fillBox (g, r, 2.5f);
                g.setColour (skc::border);
                grimoire::drawBox (g, r.reduced (0.5f), 2.5f, 1.0f);
                g.setColour (liveT ? skc::text : skc::dim);
                g.setFont (skc::sans (10.5f, true));
                g.drawFittedText (proc.threadTitle (t), juce::Rectangle<int> (4, (int) r.getY() + 1, getWidth() - 50, 13), juce::Justification::centredLeft, 1, 0.7f);
                g.setFont (skc::sans (9.0f));
                g.setColour (skc::dim);
                g.drawFittedText (proc.threadPlace (t), juce::Rectangle<int> (4, (int) r.getY() + 13, getWidth() - 20, 10), juce::Justification::centredLeft, 1, 0.7f);
                // the amount: a bar from the middle; the phase for LFOs and steps
                const auto ab = juce::Rectangle<float> (4.0f, r.getBottom() - 7.0f, (float) getWidth() - 24.0f, 4.0f);
                drawBar (g, ab, t.amount, true, gold().withAlpha (0.45f));
                {
                    // what it sends now: a needle riding the bar
                    const float now = juce::jlimit (-1.0f, 1.0f, t.amount * valueOf (t.src));
                    glowDot (g, { ab.getCentreX() + now * ab.getWidth() * 0.5f, ab.getCentreY() }, 1.5f, gold());
                }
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
                if (shared != nullptr && shared->openThreadMenu) shared->openThreadMenu (ti, this, e.position);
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
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (w.deltaY == 0.0f) return; first += w.deltaY < 0 ? 1 : -1; repaint(); }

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
            if (shared != nullptr && shared->openPicker) shared->openPicker (sel(), 0, -1);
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
            grimoire::fillBox (g, getLocalBounds().toFloat(), 3.0f);
            g.setColour (skc::line);
            g.drawHorizontalLine ((int) mid, 0.0f, (float) getWidth());
            for (int s = 0; s < 16; ++s)
            {
                const float v = proc.getParam (stepP (k, s)) / 100.0f;
                const float glow = shared != nullptr ? shared->stepGlow[k][s] : 0.0f;
                const float y0 = mid, y1 = mid - v * (mid - 10.0f);
                const auto bar = juce::Rectangle<float>::leftTopRightBottom ((float) s * w + 2.0f, juce::jmin (y0, y1), (float) (s + 1) * w - 2.0f, juce::jmax (y0, y1) + 1.0f);
                if (s >= len) { g.setColour (skc::line.withAlpha (0.5f)); g.fillRect (bar); continue; }
                g.setGradientFill (juce::ColourGradient (gold().interpolatedWith (skc::spark, glow).withAlpha (0.35f + 0.55f * glow), 0.0f, y1,
                                                         gold().withAlpha (0.12f), 0.0f, y0, false));
                g.fillRect (bar);
                g.setColour (gold().interpolatedWith (skc::spark, glow));
                g.fillRect (bar.getX(), y1 - 1.0f, bar.getWidth(), 2.0f);
                if (glow > 0.05f) { g.setColour (flameCol().withAlpha (0.12f * glow)); g.fillRect (bar.expanded (2.0f, 0.0f)); }
                if (s == playing) candle (g, bar.getCentreX(), juce::jmin (y0, y1) - 1.0f, 9.0f, 1.0f, (float) s);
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

    // the chosen source's screen, synth style: a grid, the shape with light under it, a head with an afterglow, a red mark
    // for each thread that runs at its own phase, the source's sigil, and sixteen candles that burn along the bar
    class Scope : public juce::Component
    {
    public:
        explicit Scope (PuppeteerProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setColour (juce::Colour (0xff0b0708));
            grimoire::fillBox (g, b, 3.0f);
            g.setColour (skc::screenLine.withAlpha (0.6f));
            grimoire::drawBox (g, b.reduced (0.5f), 3.0f, 1.0f);
            if (shared == nullptr) return;
            const int s = shared->sel;
            const bool bi = srcBipolar (proc, s);
            const auto scr = b.reduced (4.0f, 4.0f).withTrimmedTop (12.0f).withTrimmedBottom (12.0f);
            // the grid: quarters of the cycle (or of the trace), the centre line
            for (int i = 1; i < 8; ++i)
            {
                g.setColour ((i % 2 == 0 ? skc::screenLine : skc::screenLine.withAlpha (0.4f)));
                g.drawVerticalLine ((int) (scr.getX() + scr.getWidth() * (float) i / 8.0f), scr.getY(), scr.getBottom());
            }
            g.setColour (skc::screenLine);
            g.drawHorizontalLine ((int) (bi ? scr.getCentreY() : scr.getBottom()), scr.getX(), scr.getRight());

            const auto pic = picture (s, scr, bi, Shared::kHist);
            if (pic.ok)
            {
                fillUnder (g, pic, scr, gold(), 0.32f);
                glowStroke (g, pic.line, juce::Colour (0xffffd27a), 1.6f, 1.0f);
                // the afterglow: where the head was a moment ago
                trail[(size_t) tpos] = pic.head; tpos = (tpos + 1) % (int) trail.size(); tfill = juce::jmin ((int) trail.size(), tfill + 1);
                for (int i = 0; i < tfill; ++i)
                {
                    const auto& q = trail[(size_t) ((tpos - tfill + i + (int) trail.size()) % (int) trail.size())];
                    if (isPeriodic (s) && q.x > pic.head.x + 0.5f) continue;   // the cycle wrapped
                    const float k = (float) (i + 1) / (float) tfill;
                    g.setColour (juce::Colour (0xffffd27a).withAlpha (0.06f + 0.4f * k));
                    g.fillEllipse (q.x - 1.0f - 1.6f * k, q.y - 1.0f - 1.6f * k, 2.0f + 3.2f * k, 2.0f + 3.2f * k);
                }
                if (isPeriodic (s))
                {
                    g.setColour (juce::Colour (0xffffd27a).withAlpha (0.4f));
                    g.drawVerticalLine ((int) pic.head.x, scr.getY(), scr.getBottom());
                    // the threads that run at their own phase: a red mark where each of them is
                    const int k = s - srcLfo;
                    const double cyc = shared->v.cyc[k];
                    for (auto& t : proc.threads())
                    {
                        if (t.src != s || std::abs (t.phase) < 0.001f) continue;
                        const double c = cyc + (double) t.phase, f = c - std::floor (c);
                        const float x = scr.getX() + (float) f * scr.getWidth();
                        const float val = sk::link::evalPeriodic (shared->v.defs[k], c);
                        const float y = bi ? scr.getCentreY() - val * scr.getHeight() * 0.5f : scr.getBottom() - val * scr.getHeight();
                        g.setColour (crimson().withAlpha (0.35f));
                        g.drawVerticalLine ((int) x, scr.getY(), scr.getBottom());
                        g.setColour (crimson().brighter (0.3f));
                        g.fillEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f);
                    }
                }
                glowDot (g, pic.head, 2.2f, juce::Colour (0xffffd27a));
            }

            // the header: the source's sigil, its name and range, its value now
            sk::sigilui::draw (g, kSourceNames[s], juce::Rectangle<float> (b.getX() + 4.0f, b.getY() + 1.0f, 12.0f, 12.0f), crimson().brighter (0.2f), 0.9f);
            g.setColour (skc::screenText);
            g.setFont (skc::sans (10.0f, true));
            g.drawText (juce::String (kSourceNames[s]).toUpperCase() + (bi ? "   -1..1" : "   0..1"), juce::Rectangle<float> (b.getX() + 19.0f, b.getY() + 1.0f, 200.0f, 12.0f), juce::Justification::centredLeft, false);
            g.setColour (juce::Colour (0xffffd27a));
            const float v = valueOf (s);
            g.drawText ((bi && v >= 0.0f ? "+" : "") + juce::String (v, 2), juce::Rectangle<float> (b.getRight() - 64.0f, b.getY() + 1.0f, 58.0f, 12.0f), juce::Justification::centredRight, false);

            // sixteen candles along the bar: the sixteenth that plays burns bright, the rest smoulder
            const double beat = shared->beat;
            const int six = (int) std::floor (beat * 4.0) % 16;
            const float frac = (float) (beat * 4.0 - std::floor (beat * 4.0));
            for (int i = 0; i < 16; ++i)
            {
                const float x = b.getX() + 10.0f + (b.getWidth() - 20.0f) * ((float) i + 0.5f) / 16.0f;
                const float lit = i == ((six + 16) % 16) ? 1.0f - 0.5f * frac : (i % 4 == 0 ? 0.22f : 0.08f);
                candle (g, x, b.getBottom() - 5.0f, 7.0f, lit, (float) i);
            }
        }
        void reset() { tfill = 0; }
    private:
        PuppeteerProcessor& proc;
        std::array<juce::Point<float>, 12> trail {};
        int tpos = 0, tfill = 0;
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
            scope.reset();
            resized();
            repaint();
        }
        void resized() override
        {
            const bool steps = cur >= srcSteps && cur < srcSteps + 2;
            scope.setBounds (0, 0, getWidth(), 60);
            for (auto& pn : panes) pn->setBounds (0, steps ? 0 : 64, getWidth(), getHeight() - (steps ? 0 : 64));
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
                p->setTop (std::move (k), 70);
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
                b->setTooltip ("Choose a signal one of the linked plugins publishes (its levels, and its own: Slumber's echo and fog, Aether's pitch and hits). Plugins that publish only levels show In Level and Out Level.");
                earButtons[(size_t) k] = b;
                p->left.note ("A signal from a linked plugin, as a source: one plugin's sound moves another's settings.");
            }
            return p;
        }

        void chooseEar (int k)
        {
            if (shared != nullptr && shared->openPicker) shared->openPicker (srcListen + k, 0, k);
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

    //==========================================================================
    // The binding picker: a page laid over the window. The linked plugins down the left (track colour, plugin, track),
    // a search line, and the chosen plugin's parameters as tiles (each with a small mark for a dial, a switch or a list,
    // and its range); tiles already bound to this source are gold with their amount. Hover a tile and a thread runs to it
    // from the source's sigil. Click binds and closes; Shift-click binds and keeps it open; Esc or a click outside closes.
    // For a Listen source the tiles are the plugin's signals.
    class Picker : public juce::Component, private juce::Timer
    {
    public:
        Picker (PuppeteerProcessor& p, int source, uint64_t target, int earSlot, std::function<void()> onClose)
            : proc (p), src (source), ear (earSlot), close (std::move (onClose))
        {
            const auto& L = proc.linked();
            chosen = target;
            if (chosen == 0 && ! L.empty())
            {
                chosen = L.front().id;
                if (ear >= 0 && proc.ear (ear).target != 0 && proc.findLinked (proc.ear (ear).target) != nullptr) chosen = proc.ear (ear).target;
            }
            search.setTextToShowWhenEmpty (ear >= 0 ? "Search signals" : "Search parameters", skc::dim);
            search.setFont (skc::sans (12.5f));
            search.setColour (juce::TextEditor::backgroundColourId, skc::bg.withAlpha (0.9f));
            search.setColour (juce::TextEditor::textColourId, skc::text);
            search.setColour (juce::TextEditor::outlineColourId, skc::line);
            search.setColour (juce::TextEditor::focusedOutlineColourId, gold());
            search.setColour (juce::TextEditor::highlightColourId, gold().withAlpha (0.3f));
            search.setColour (juce::CaretComponent::caretColourId, gold());
            search.onTextChange = [this] { scroll = 0; hover = -1; repaint(); };
            search.onEscapeKey = [this] { dismiss(); };
            search.onReturnKey = [this] { const auto t = tiles(); if (t.size() == 1) bind (t.front(), false); };
            addAndMakeVisible (search);
            setWantsKeyboardFocus (true);
            startTimerHz (30);
        }

        void resized() override
        {
            panel = juce::Rectangle<float> (0.0f, 0.0f, 600.0f, 392.0f).withCentre (getLocalBounds().toFloat().getCentre());
            search.setBounds (juce::Rectangle<float> (panel.getX() + 196.0f, panel.getY() + 58.0f, panel.getWidth() - 214.0f, 26.0f).toNearestInt());
        }
        void visibilityChanged() override { if (isShowing()) search.grabKeyboardFocus(); }

        void paint (juce::Graphics& g) override
        {
            const float a = juce::jmin (1.0f, appear);
            const float tt = (float) nowSec();
            g.setColour (juce::Colours::black.withAlpha (0.55f * a));
            g.fillAll();
            g.setColour (crimson().withAlpha (0.06f * a));
            g.fillAll();

            // the page: soot, a gold edge, a summoning circle watermark, embers
            const auto P = panel.translated (0.0f, (1.0f - a) * 10.0f);
            g.setGradientFill (juce::ColourGradient (skc::panel.brighter (0.06f), P.getX(), P.getY(), skc::bg, P.getX(), P.getBottom(), false));
            grimoire::fillBox (g, P, 6.0f);
            g.setColour (gold().withAlpha (0.55f * a));
            grimoire::drawBox (g, P.reduced (0.5f), 6.0f, 1.2f);
            g.setColour (gold().withAlpha (0.18f * a));
            grimoire::drawBox (g, P.reduced (4.0f), 4.0f, 0.8f);
            for (int c = 0; c < 4; ++c)
            {
                // a diamond in each corner
                const float x = c % 2 == 0 ? P.getX() + 10.0f : P.getRight() - 10.0f, y = c < 2 ? P.getY() + 10.0f : P.getBottom() - 10.0f;
                juce::Path dm; dm.addTriangle (x - 4, y, x, y - 4, x + 4, y); dm.addTriangle (x - 4, y, x, y + 4, x + 4, y);
                g.setColour (gold().withAlpha (0.7f * a)); g.fillPath (dm);
            }
            {
                const juce::Point<float> c (P.getRight() - 120.0f, P.getBottom() - 110.0f);
                const float R = 150.0f;
                g.setColour (gold().withAlpha (0.045f * a));
                g.drawEllipse (c.x - R, c.y - R, 2 * R, 2 * R, 1.0f);
                g.drawEllipse (c.x - R + 18, c.y - R + 18, 2 * R - 36, 2 * R - 36, 0.8f);
                juce::Path star;
                for (int i = 0; i <= 7; ++i)
                {
                    const float an = tt * 0.04f + (float) ((i * 3) % 7) / 7.0f * juce::MathConstants<float>::twoPi;
                    const juce::Point<float> q (c.x + (R - 18) * std::sin (an), c.y - (R - 18) * std::cos (an));
                    if (i == 0) star.startNewSubPath (q); else star.lineTo (q);
                }
                g.setColour (crimson().withAlpha (0.06f * a));
                g.strokePath (star, juce::PathStrokeType (0.8f));
            }
            for (int i = 0; i < 16; ++i)
            {
                const float h1 = std::fmod ((float) i * 0.618f, 1.0f), h2 = std::fmod ((float) i * 0.414f + 0.3f, 1.0f);
                const float y = P.getBottom() - std::fmod (tt * (5.0f + 9.0f * h2) + h1 * P.getHeight(), P.getHeight());
                const float x = P.getX() + 20.0f + h1 * (P.getWidth() - 40.0f) + 4.0f * std::sin (tt + (float) i);
                const float life = (y - P.getY()) / P.getHeight();
                g.setColour ((h2 > 0.5f ? flameCol() : crimson()).withAlpha (0.25f * life * a));
                g.fillEllipse (x - 1.0f, y - 1.0f, 2.0f, 2.0f);
            }

            // the header: the source's sigil between two candles, what is being bound, a close mark
            sig = juce::Rectangle<float> (P.getX() + 30.0f, P.getY() + 12.0f, 34.0f, 34.0f);
            const float v = std::abs (valueOf (src));
            g.setColour (crimson().withAlpha ((0.12f + 0.2f * v) * a));
            g.fillEllipse (sig.expanded (6.0f));
            sk::sigilui::draw (g, kSourceNames[src], sig, juce::Colour (0xffffd27a).withAlpha (a), 1.3f);
            candle (g, sig.getX() - 12.0f, sig.getBottom() - 4.0f, 10.0f, 0.8f, 1.0f);
            candle (g, sig.getRight() + 12.0f, sig.getBottom() - 4.0f, 10.0f, 0.8f, 2.0f);
            g.setColour (gold().withAlpha (a));
            g.setFont ((grimoire::on() ? grimoire::display (19.0f) : skc::title (15.0f)).withExtraKerningFactor (0.08f));
            const juce::String what = ear >= 0 ? "LISTEN " + juce::String (ear + 1) : "BIND " + juce::String (kSourceNames[src]).toUpperCase();
            g.drawText (what, juce::Rectangle<float> (P.getX() + 92.0f, P.getY() + 12.0f, 360.0f, 22.0f), juce::Justification::centredLeft, false);
            g.setColour (skc::dim.withAlpha (a));
            g.setFont (grimoire::on() ? grimoire::italic (13.0f) : skc::sans (11.0f));
            g.drawText (ear >= 0 ? "choose a signal a linked plugin gives" : "choose what it moves", juce::Rectangle<float> (P.getX() + 92.0f, P.getY() + 32.0f, 360.0f, 16.0f), juce::Justification::centredLeft, false);
            closeRect = juce::Rectangle<float> (P.getRight() - 34.0f, P.getY() + 12.0f, 20.0f, 20.0f);
            g.setColour ((hoverClose ? skc::text : skc::dim).withAlpha (a));
            g.drawLine (closeRect.getX() + 5, closeRect.getY() + 5, closeRect.getRight() - 5, closeRect.getBottom() - 5, 1.4f);
            g.drawLine (closeRect.getRight() - 5, closeRect.getY() + 5, closeRect.getX() + 5, closeRect.getBottom() - 5, 1.4f);

            // the linked plugins
            const auto& L = proc.linked();
            g.setColour (gold().withAlpha (0.8f * a));
            g.setFont ((grimoire::on() ? grimoire::display (12.5f) : skc::title (10.0f)).withExtraKerningFactor (0.14f));
            g.drawText ("LINKED", juce::Rectangle<float> (P.getX() + 20.0f, P.getY() + 62.0f, 160.0f, 16.0f), juce::Justification::centredLeft, false);
            if (L.empty())
            {
                g.setColour (skc::dim.withAlpha (a));
                g.setFont (skc::sans (11.5f));
                g.drawFittedText ("No plugins linked yet. Put any Audio Summoner plugin on a track (an effect or an instrument) and it appears here.", juce::Rectangle<float> (P.getX() + 20.0f, P.getY() + 84.0f, 160.0f, 60.0f).toNearestInt(), juce::Justification::topLeft, 4, 0.9f);
            }
            plugFirst = juce::jlimit (0, juce::jmax (0, (int) L.size() - kPlugVis), plugFirst);
            if ((int) L.size() > kPlugVis)
            {
                g.setColour (skc::dim.withAlpha (a));
                g.setFont (skc::sans (9.5f));
                g.drawText (juce::String (plugFirst + 1) + "-" + juce::String (juce::jmin ((int) L.size(), plugFirst + kPlugVis)) + " of " + juce::String ((int) L.size()) + " (scroll)",
                            juce::Rectangle<float> (P.getX() + 16.0f, P.getBottom() - 26.0f, 164.0f, 14.0f), juce::Justification::centredLeft, false);
            }
            for (int v = 0; v < kPlugVis && plugFirst + v < (int) L.size(); ++v)
            {
                const int i = plugFirst + v;
                const auto r = plugRect (v);
                const bool on = L[(size_t) i].id == chosen, hov = i == hoverPlug;
                g.setColour ((on ? gold().withAlpha (0.16f) : (hov ? skc::panel.brighter (0.15f) : skc::panel)).withMultipliedAlpha (a));
                grimoire::fillBox (g, r, 3.0f);
                g.setColour ((on ? gold() : skc::border).withAlpha (a));
                grimoire::drawBox (g, r.reduced (0.5f), 3.0f, on ? 1.4f : 1.0f);
                g.setColour ((L[(size_t) i].colour.getAlpha() > 0 ? L[(size_t) i].colour : skc::dim).withAlpha (a));
                g.fillRect (r.getX() + 4.0f, r.getY() + 6.0f, 3.0f, r.getHeight() - 12.0f);
                g.setColour (skc::text.withAlpha (a));
                g.setFont (skc::sans (11.5f, true));
                g.drawFittedText (L[(size_t) i].plugin, r.withTrimmedLeft (13.0f).withHeight (18.0f).translated (0, 3).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
                g.setColour (skc::dim.withAlpha (a));
                g.setFont (skc::sans (10.0f));
                const auto tr = L[(size_t) i].track.isNotEmpty() ? L[(size_t) i].track : juce::String ("slot ") + juce::String (L[(size_t) i].slot + 1);
                g.drawFittedText (tr, r.withTrimmedLeft (13.0f).withTrimmedTop (18.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
                int bound = 0;
                for (auto& t : proc.threads()) if (t.target == L[(size_t) i].id && t.src == src) ++bound;
                for (int k = 0; k < juce::jmin (4, bound); ++k) { g.setColour (gold().withAlpha (a)); g.fillEllipse (r.getRight() - 9.0f - (float) k * 5.0f, r.getY() + 6.0f, 3.5f, 3.5f); }
            }

            // the tiles
            const auto T = tiles();
            const auto area = tileArea();
            g.saveState();
            g.reduceClipRegion (area.toNearestInt());
            for (int i = 0; i < (int) T.size(); ++i)
            {
                const auto r = tileRect (i);
                if (! r.intersects (area)) continue;
                drawTile (g, T[(size_t) i], r, i == hover, a);
            }
            g.restoreState();
            if (T.empty() && ! L.empty())
            {
                g.setColour (skc::dim.withAlpha (a));
                g.setFont (grimoire::on() ? grimoire::italic (13.0f) : skc::sans (11.0f));
                g.drawText ("Nothing here by that name.", area, juce::Justification::centred, false);
            }

            // hover: a thread runs from the sigil to the tile, sparks flowing down it
            if (juce::isPositiveAndBelow (hover, (int) T.size()))
            {
                const auto r = tileRect (hover);
                if (r.intersects (area))
                {
                    juce::Path p;
                    const juce::Point<float> s0 (sig.getCentreX(), sig.getBottom() + 4.0f), e (r.getX() + 6.0f, r.getCentreY());
                    p.startNewSubPath (s0);
                    p.cubicTo (s0.x, s0.y + 80.0f, e.x - 70.0f, e.y, e.x, e.y);
                    glowStroke (g, p, gold().withAlpha (0.55f * a), 1.2f, 0.8f);
                    const float len = p.getLength();
                    for (int k = 0; k < 6; ++k) glowDot (g, p.getPointAlongPath (len * std::fmod ((float) k / 6.0f + tt * 0.6f, 1.0f)), 1.1f, gold(), 0.8f * a);
                    g.setColour (crimson().brighter (0.3f).withAlpha (a));
                    g.fillEllipse (e.x - 3.0f, e.y - 3.0f, 6.0f, 6.0f);
                }
            }

            // the foot
            g.setColour (skc::dim.withAlpha (a));
            g.setFont (grimoire::on() ? grimoire::italic (12.5f) : skc::sans (10.5f));
            if (note.isNotEmpty()) { g.setColour (crimson().brighter (0.4f).withAlpha (a)); }
            g.drawText (note.isNotEmpty() ? note : juce::String::fromUTF8 (ear >= 0 ? "Click to listen  \xc2\xb7  Esc to close" : "Click a tile to bind or unbind  \xc2\xb7  Shift-click to bind several  \xc2\xb7  Esc to close"),
                        juce::Rectangle<float> (P.getX() + 196.0f, P.getBottom() - 26.0f, P.getWidth() - 214.0f, 16.0f), juce::Justification::centredLeft, false);
        }

        void mouseMove (const juce::MouseEvent& e) override
        {
            const int h = tileAt (e.position), hp = plugAt (e.position);
            const bool hc = closeRect.contains (e.position);
            if (h != hover || hp != hoverPlug || hc != hoverClose) { hover = h; hoverPlug = hp; hoverClose = hc; repaint(); }
            setMouseCursor (h >= 0 || hp >= 0 || hc ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (! panel.contains (e.position) || closeRect.contains (e.position)) { dismiss(); return; }
            if (const int hp = plugAt (e.position); hp >= 0)
            {
                chosen = proc.linked()[(size_t) hp].id; scroll = 0; hover = -1; repaint(); return;
            }
            const auto T = tiles();
            if (const int h = tileAt (e.position); juce::isPositiveAndBelow (h, (int) T.size())) bind (T[(size_t) h], e.mods.isShiftDown());
        }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            if (w.deltaY == 0.0f) return;
            if (e.position.x < panel.getX() + 190.0f)   // over the list of plugins
            {
                plugFirst = juce::jlimit (0, juce::jmax (0, (int) proc.linked().size() - kPlugVis), plugFirst + (w.deltaY < 0 ? 1 : -1));
                repaint();
                return;
            }
            const int rows = ((int) tiles().size() + kCols - 1) / kCols;
            const int vis = (int) (tileArea().getHeight() / kRowH);
            scroll = juce::jlimit (0, juce::jmax (0, rows - vis), scroll + (w.deltaY < 0 ? 1 : -1));
            repaint();
        }
        bool keyPressed (const juce::KeyPress& k) override { if (k == juce::KeyPress::escapeKey) { dismiss(); return true; } return false; }

    private:
        static constexpr int kCols = 3;
        static constexpr int kPlugVis = 8;   // plugins shown at once in the list (scroll for the rest)
        int plugFirst = 0;
        juce::String note;
        static constexpr float kRowH = 46.0f;
        struct Tile { juce::String id, name, info; int kind = 0; bool bound = false; float amount = 0.0f; };

        std::vector<Tile> tiles() const
        {
            std::vector<Tile> t;
            const auto* l = proc.findLinked (chosen);
            if (l == nullptr) return t;
            const auto q = search.getText().trim();
            if (ear >= 0)
            {
                for (auto& sname : l->signals)
                {
                    if (q.isNotEmpty() && ! sname.containsIgnoreCase (q)) continue;
                    const bool b = proc.ear (ear).target == l->id && proc.ear (ear).signal == sname;
                    t.push_back ({ sname, sname, "0..1", 3, b, 0.0f });
                }
                return t;
            }
            for (int i = 0; i < (int) l->params.size(); ++i)
            {
                const auto& pr = l->params[(size_t) i];
                if (q.isNotEmpty() && ! pr.second.containsIgnoreCase (q)) continue;
                Tile tl { pr.first, pr.second, {}, 0, false, 0.0f };
                if (i < (int) l->ranges.size())
                {
                    const auto& rg = l->ranges[(size_t) i];
                    tl.kind = rg.kind;
                    if (rg.kind == 1) tl.info = "switch";
                    else if (rg.kind == 2) tl.info = juce::String (rg.choices) + " choices";
                    else tl.info = juce::String (rg.lo, std::abs (rg.hi - rg.lo) < 10.0f ? 2 : 0) + " .. " + juce::String (rg.hi, std::abs (rg.hi - rg.lo) < 10.0f ? 2 : 0);
                }
                for (auto& th : proc.threads())
                    if (th.target == l->id && th.param == pr.first && th.src == src) { tl.bound = true; tl.amount = th.amount; }
                t.push_back (tl);
            }
            return t;
        }

        void drawTile (juce::Graphics& g, const Tile& t, juce::Rectangle<float> r, bool hov, float a)
        {
            g.setColour ((t.bound ? gold().withAlpha (0.15f) : (hov ? skc::panel.brighter (0.18f) : skc::panel.withAlpha (0.92f))).withMultipliedAlpha (a));
            grimoire::fillBox (g, r, 3.0f);
            if (hov) { g.setColour (gold().withAlpha (0.18f * a)); grimoire::drawBox (g, r.expanded (1.5f), 4.0f, 3.0f); }
            g.setColour ((t.bound || hov ? gold() : skc::border).withAlpha (a));
            grimoire::drawBox (g, r.reduced (0.5f), 3.0f, t.bound || hov ? 1.3f : 1.0f);
            // a small mark for what it is: a dial, a switch, a list, a signal
            const auto m = juce::Rectangle<float> (r.getX() + 8.0f, r.getCentreY() - 8.0f, 16.0f, 16.0f);
            const auto mc = (t.bound || hov ? juce::Colour (0xffffd27a) : gold().withAlpha (0.7f)).withMultipliedAlpha (a);
            g.setColour (mc);
            if (t.kind == 0)
            {
                juce::Path arc; arc.addCentredArc (m.getCentreX(), m.getCentreY(), 6.5f, 6.5f, 0.0f, -2.4f, 2.4f, true);
                g.strokePath (arc, juce::PathStrokeType (1.4f));
                g.drawLine (m.getCentreX(), m.getCentreY(), m.getCentreX() + 4.5f, m.getCentreY() - 4.5f, 1.4f);
            }
            else if (t.kind == 1)
            {
                grimoire::drawBox (g, m.reduced (1.0f, 4.5f), 3.5f, 1.2f);
                g.fillEllipse (m.getRight() - 8.0f, m.getCentreY() - 2.5f, 5.0f, 5.0f);
            }
            else if (t.kind == 2)
            {
                for (int k = 0; k < 3; ++k) { g.fillEllipse (m.getX() + 1.0f, m.getY() + 3.0f + (float) k * 4.5f, 2.2f, 2.2f); g.drawLine (m.getX() + 5.0f, m.getY() + 4.1f + (float) k * 4.5f, m.getRight() - 1.0f, m.getY() + 4.1f + (float) k * 4.5f, 1.0f); }
            }
            else
            {
                juce::Path w;
                for (int k = 0; k <= 16; ++k) { const float x = m.getX() + (float) k, y = m.getCentreY() - 5.0f * std::sin ((float) k * 0.6f + (float) nowSec() * 3.0f) * std::exp (-0.08f * (float) k); if (k == 0) w.startNewSubPath (x, y); else w.lineTo (x, y); }
                g.strokePath (w, juce::PathStrokeType (1.2f));
            }
            g.setColour (skc::text.withAlpha (a));
            g.setFont (skc::sans (11.5f, true));
            g.drawFittedText (t.name, juce::Rectangle<float> (r.getX() + 30.0f, r.getY() + 5.0f, r.getWidth() - 36.0f, 16.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
            g.setColour ((t.bound ? gold() : skc::dim).withAlpha (a));
            g.setFont (skc::sans (10.0f, t.bound));
            const juce::String sub = t.bound ? (ear >= 0 ? juce::String ("listening") : "bound  " + juce::String ((int) std::lround (t.amount * 100.0f)) + " %") : t.info;
            g.drawFittedText (sub, juce::Rectangle<float> (r.getX() + 30.0f, r.getY() + 21.0f, r.getWidth() - 36.0f, 14.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
        }

        void bind (const Tile& t, bool keepOpen)
        {
            if (ear >= 0) proc.setEar (ear, chosen, t.id);
            else if (t.bound)
            {
                // a bound tile is a thread that exists: clicking it again unbinds it
                const auto& th = proc.threads();
                for (int i = 0; i < (int) th.size(); ++i)
                    if (th[(size_t) i].src == src && th[(size_t) i].target == chosen && th[(size_t) i].param == t.id) { proc.removeThread (i); break; }
            }
            else if (! proc.addThread (src, chosen, t.id)) note = proc.fullReason (chosen);
            if (keepOpen) repaint(); else dismiss();
        }
        void dismiss() { stopTimer(); if (close) { auto c = close; close = nullptr; c(); } }

        void timerCallback() override
        {
            if (appear < 1.0f) appear = juce::jmin (1.0f, appear + 0.2f);
            repaint();
        }

        juce::Rectangle<float> plugRect (int i) const { return { panel.getX() + 16.0f, panel.getY() + 84.0f + (float) i * 34.0f, 164.0f, 30.0f }; }
        int plugAt (juce::Point<float> p) const
        {
            for (int v = 0; v < kPlugVis && plugFirst + v < (int) proc.linked().size(); ++v) if (plugRect (v).contains (p)) return plugFirst + v;
            return -1;
        }
        juce::Rectangle<float> tileArea() const { return { panel.getX() + 196.0f, panel.getY() + 94.0f, panel.getWidth() - 214.0f, panel.getHeight() - 128.0f }; }
        juce::Rectangle<float> tileRect (int i) const
        {
            const auto A = tileArea();
            const float w = (A.getWidth() - 8.0f * (kCols - 1)) / kCols;
            const int row = i / kCols - scroll, col = i % kCols;
            return { A.getX() + (float) col * (w + 8.0f), A.getY() + (float) row * kRowH, w, kRowH - 8.0f };
        }
        int tileAt (juce::Point<float> p) const
        {
            if (! tileArea().contains (p)) return -1;
            const int n = (int) tiles().size();
            for (int i = 0; i < n; ++i) if (tileRect (i).contains (p)) return i;
            return -1;
        }

        PuppeteerProcessor& proc;
        int src, ear;
        std::function<void()> close;
        uint64_t chosen = 0;
        juce::TextEditor search;
        juce::Rectangle<float> panel, sig, closeRect;
        int hover = -1, hoverPlug = -1, scroll = 0;
        bool hoverClose = false;
        float appear = 0.0f;
    };

    //==========================================================================
    // A thread's menu, in the picker's dress: a small page where you right-clicked, the source's sigil and the thread's
    // name at its head, then the deeds, each with its mark; hovering lights a row and runs a spark along it. Removing
    // is in blood red. Esc or a click outside closes.
    class ThreadMenu : public juce::Component, private juce::Timer
    {
    public:
        ThreadMenu (PuppeteerProcessor& p, int threadIndex, juce::Point<float> at, std::function<void()> onClose)
            : proc (p), ti (threadIndex), anchor (at), close (std::move (onClose))
        {
            if (juce::isPositiveAndBelow (ti, (int) proc.threads().size()))
            {
                const auto& t = proc.threads()[(size_t) ti];
                title = proc.threadTitle (t);
                place = proc.threadPlace (t);
                src = t.src;
                items.push_back ({ 1, "Full strength", "100 %", 0 });
                items.push_back ({ 2, "Full, turned over", "-100 %", 1 });
                items.push_back ({ 3, "Invert", "flip the sign", 2 });
                items.push_back ({ 4, "Back to a quarter", "25 %", 3 });
                if (isPeriodic (t.src)) items.push_back ({ 5, "Phase to zero", juce::String ((int) std::lround (t.phase * 360.0f)) + juce::String::fromUTF8 ("\xc2\xb0 now"), 4 });
                items.push_back ({ 6, "Cut this thread", "remove it", 5 });
            }
            setWantsKeyboardFocus (true);
            startTimerHz (30);
        }

        void resized() override
        {
            const float w = 210.0f, h = 52.0f + (float) items.size() * kRowH + 10.0f;
            auto b = juce::Rectangle<float> (anchor.x + 4.0f, anchor.y + 4.0f, w, h);
            const auto area = getLocalBounds().toFloat().reduced (8.0f);
            if (b.getRight() > area.getRight()) b.setX (anchor.x - w - 4.0f);
            if (b.getBottom() > area.getBottom()) b.setY (area.getBottom() - h);
            box = b.constrainedWithin (area);
        }

        void paint (juce::Graphics& g) override
        {
            const float a = juce::jmin (1.0f, appear), tt = (float) nowSec();
            g.setColour (juce::Colours::black.withAlpha (0.22f * a));
            g.fillAll();
            const auto B = box.translated (0.0f, (1.0f - a) * 6.0f);
            g.setColour (juce::Colours::black.withAlpha (0.45f * a));
            grimoire::fillBox (g, B.translated (3.0f, 5.0f), 6.0f);
            g.setGradientFill (juce::ColourGradient (skc::panel.brighter (0.07f), B.getX(), B.getY(), skc::bg, B.getX(), B.getBottom(), false));
            grimoire::fillBox (g, B, 5.0f);
            g.setColour (gold().withAlpha (0.55f * a));
            grimoire::drawBox (g, B.reduced (0.5f), 5.0f, 1.2f);
            g.setColour (gold().withAlpha (0.16f * a));
            grimoire::drawBox (g, B.reduced (3.5f), 3.5f, 0.8f);
            for (int c = 0; c < 4; ++c)
            {
                const float x = c % 2 == 0 ? B.getX() + 8.0f : B.getRight() - 8.0f, y = c < 2 ? B.getY() + 8.0f : B.getBottom() - 8.0f;
                juce::Path dm; dm.addTriangle (x - 3, y, x, y - 3, x + 3, y); dm.addTriangle (x - 3, y, x, y + 3, x + 3, y);
                g.setColour (gold().withAlpha (0.7f * a)); g.fillPath (dm);
            }

            // the head: the source's sigil, the thread's name and where it goes
            const auto sg = juce::Rectangle<float> (B.getX() + 14.0f, B.getY() + 12.0f, 24.0f, 24.0f);
            g.setColour (crimson().withAlpha ((0.12f + 0.18f * std::abs (valueOf (src))) * a));
            g.fillEllipse (sg.expanded (4.0f));
            sk::sigilui::draw (g, kSourceNames[src], sg, juce::Colour (0xffffd27a).withAlpha (a), 1.1f);
            g.setColour (skc::text.withAlpha (a));
            g.setFont (skc::sans (12.5f, true));
            g.drawFittedText (title, juce::Rectangle<float> (B.getX() + 46.0f, B.getY() + 10.0f, B.getWidth() - 56.0f, 16.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
            g.setColour (skc::dim.withAlpha (a));
            g.setFont (skc::sans (10.0f));
            g.drawFittedText (juce::String (kSourceNames[src]) + juce::String::fromUTF8 ("  \xe2\x86\x92  ") + place,
                              juce::Rectangle<float> (B.getX() + 46.0f, B.getY() + 26.0f, B.getWidth() - 56.0f, 13.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
            g.setColour (gold().withAlpha (0.3f * a));
            g.drawHorizontalLine ((int) (B.getY() + 46.0f), B.getX() + 12.0f, B.getRight() - 12.0f);

            // the deeds
            for (int i = 0; i < (int) items.size(); ++i)
            {
                const auto r = rowRect (i).translated (0.0f, (1.0f - a) * 6.0f);
                const auto& it = items[(size_t) i];
                const bool hov = i == hover, cut = it.id == 6;
                const auto ink = cut ? crimson().brighter (0.35f) : juce::Colour (0xffffd27a);
                if (hov)
                {
                    g.setColour ((cut ? crimson() : gold()).withAlpha (0.16f * a));
                    grimoire::fillBox (g, r, 3.0f);
                    g.setColour ((cut ? crimson() : gold()).withAlpha (0.45f * a));
                    grimoire::drawBox (g, r.reduced (0.5f), 3.0f, 1.0f);
                    const float u = std::fmod (tt * 0.9f, 1.0f);
                    glowDot (g, { r.getX() + 30.0f + u * (r.getWidth() - 40.0f), r.getBottom() - 2.0f }, 0.9f, cut ? crimson() : gold(), 0.8f * a);
                }
                drawMark (g, it.mark, juce::Rectangle<float> (r.getX() + 6.0f, r.getCentreY() - 7.0f, 14.0f, 14.0f), (hov ? ink : ink.withAlpha (0.7f)).withMultipliedAlpha (a));
                g.setColour ((cut ? ink : skc::text).withAlpha (a));
                g.setFont (skc::sans (11.5f, hov));
                g.drawText (it.label, juce::Rectangle<float> (r.getX() + 28.0f, r.getY(), r.getWidth() - 90.0f, r.getHeight()), juce::Justification::centredLeft, false);
                g.setColour ((hov ? ink : skc::dim).withAlpha (a));
                g.setFont (skc::sans (10.0f));
                g.drawText (it.note, juce::Rectangle<float> (r.getRight() - 84.0f, r.getY(), 78.0f, r.getHeight()), juce::Justification::centredRight, false);
            }
        }

        void mouseMove (const juce::MouseEvent& e) override
        {
            int h = -1;
            for (int i = 0; i < (int) items.size(); ++i) if (rowRect (i).contains (e.position)) h = i;
            if (h != hover) { hover = h; repaint(); }
            setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (! box.contains (e.position)) { dismiss(); return; }
            for (int i = 0; i < (int) items.size(); ++i)
                if (rowRect (i).contains (e.position)) { act (items[(size_t) i].id); dismiss(); return; }
        }
        bool keyPressed (const juce::KeyPress& k) override { if (k == juce::KeyPress::escapeKey) { dismiss(); return true; } return false; }
        void visibilityChanged() override { if (isShowing()) grabKeyboardFocus(); }

    private:
        static constexpr float kRowH = 26.0f;
        struct Item { int id; juce::String label, note; int mark; };

        juce::Rectangle<float> rowRect (int i) const { return { box.getX() + 8.0f, box.getY() + 52.0f + (float) i * kRowH, box.getWidth() - 16.0f, kRowH - 2.0f }; }

        void drawMark (juce::Graphics& g, int mark, juce::Rectangle<float> m, juce::Colour c)
        {
            g.setColour (c);
            const auto ct = m.getCentre();
            if (mark == 0 || mark == 1)
            {
                // a full arc, up or down
                juce::Path arc; arc.addCentredArc (ct.x, ct.y, 6.0f, 6.0f, 0.0f, -2.4f, 2.4f, true);
                g.strokePath (arc, juce::PathStrokeType (1.4f));
                const float d = mark == 0 ? -1.0f : 1.0f;
                g.drawLine (ct.x, ct.y + 3.0f * d, ct.x, ct.y - 3.0f * d, 1.4f);
                juce::Path hd; hd.addTriangle (ct.x - 2.5f, ct.y - 1.0f * d, ct.x + 2.5f, ct.y - 1.0f * d, ct.x, ct.y - 4.5f * d);
                g.fillPath (hd);
            }
            else if (mark == 2)
            {
                // two arrows passing
                g.drawLine (m.getX() + 1.0f, ct.y - 3.0f, m.getRight() - 2.0f, ct.y - 3.0f, 1.3f);
                g.drawLine (m.getRight() - 1.0f, ct.y + 3.0f, m.getX() + 2.0f, ct.y + 3.0f, 1.3f);
                juce::Path a; a.addTriangle (m.getRight(), ct.y - 3.0f, m.getRight() - 4.0f, ct.y - 6.0f, m.getRight() - 4.0f, ct.y); a.addTriangle (m.getX(), ct.y + 3.0f, m.getX() + 4.0f, ct.y, m.getX() + 4.0f, ct.y + 6.0f);
                g.fillPath (a);
            }
            else if (mark == 3)
            {
                // a quarter arc
                juce::Path arc; arc.addCentredArc (ct.x, ct.y, 6.0f, 6.0f, 0.0f, -2.4f, 2.4f, true);
                g.setColour (c.withMultipliedAlpha (0.35f)); g.strokePath (arc, juce::PathStrokeType (1.2f));
                juce::Path q; q.addCentredArc (ct.x, ct.y, 6.0f, 6.0f, 0.0f, -2.4f, -1.2f, true);
                g.setColour (c); g.strokePath (q, juce::PathStrokeType (1.8f));
            }
            else if (mark == 4)
            {
                // a wave with its start marked
                juce::Path w;
                for (int k = 0; k <= 14; ++k) { const float x = m.getX() + (float) k, y = ct.y - 4.5f * std::sin ((float) k / 14.0f * juce::MathConstants<float>::twoPi); if (k == 0) w.startNewSubPath (x, y); else w.lineTo (x, y); }
                g.strokePath (w, juce::PathStrokeType (1.2f));
                g.fillEllipse (m.getX() - 1.5f, ct.y - 1.5f, 3.0f, 3.0f);
            }
            else
            {
                // shears across a cord
                g.drawLine (m.getX(), ct.y, m.getRight(), ct.y, 1.0f);
                g.drawLine (m.getX() + 3.0f, m.getY() + 1.0f, m.getRight() - 3.0f, m.getBottom() - 1.0f, 1.5f);
                g.drawLine (m.getRight() - 3.0f, m.getY() + 1.0f, m.getX() + 3.0f, m.getBottom() - 1.0f, 1.5f);
            }
        }

        void act (int id)
        {
            if (! juce::isPositiveAndBelow (ti, (int) proc.threads().size())) return;
            const auto t = proc.threads()[(size_t) ti];
            if (id == 1) proc.setAmount (ti, 1.0f);
            else if (id == 2) proc.setAmount (ti, -1.0f);
            else if (id == 3) proc.setAmount (ti, -t.amount);
            else if (id == 4) proc.setAmount (ti, 0.25f);
            else if (id == 5) proc.setPhase (ti, 0.0f);
            else if (id == 6) proc.removeThread (ti);
        }
        void dismiss() { stopTimer(); if (close) { auto c = close; close = nullptr; c(); } }
        void timerCallback() override { if (appear < 1.0f) appear = juce::jmin (1.0f, appear + 0.25f); repaint(); }

        PuppeteerProcessor& proc;
        int ti, src = 0;
        juce::Point<float> anchor;
        std::function<void()> close;
        juce::String title, place;
        std::vector<Item> items;
        juce::Rectangle<float> box;
        int hover = -1;
        float appear = 0.0f;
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
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    return sk::ui::makeEditor<PuppeteerEditor> (static_cast<PuppeteerProcessor&> (p));
}

namespace { std::unique_ptr<Shared> sharedStore; }

void PuppeteerMap::tick()
{
    if (shared == nullptr) return;
    shared->have = typed.copyView (shared->v) || shared->have;
    for (int s = 0; s < kNumSources; ++s) shared->hist[s][shared->pos] = shared->v.value[s];
    shared->pos = (shared->pos + 1) % Shared::kHist;
    if (shared->have)
    {
        shared->chaosX[shared->cpos] = shared->v.chaosX;
        shared->chaosY[shared->cpos] = shared->v.chaosY;
        shared->cpos = (shared->cpos + 1) % Shared::kTrail;
        shared->cfill = juce::jmin (Shared::kTrail, shared->cfill + 1);
        for (int k = 0; k < 2; ++k)
        {
            const int len = juce::jlimit (1, 16, shared->v.defs[4 + k].len);
            const int cur = juce::jlimit (0, len - 1, (int) (shared->v.stepPos[k] * (float) len));
            for (auto& gl : shared->stepGlow[k]) gl *= 0.86f;
            shared->stepGlow[k][cur] = 1.0f;
        }
        shared->beat = shared->v.playing ? shared->v.ppq : nowSec() * 2.0;
    }
    if (onTick) onTick();
}

void PuppeteerMap::paint (juce::Graphics& g)
{
    beginClip (g);   // (the kit's plate: its cut frame, and in Light the dark palette for everything on it)
    const auto b = getLocalBounds().toFloat();
    const float t = (float) time;
    // a velvet stage: dark, a little crimson at the foot
    juce::ColourGradient grad (skc::mapBg.brighter (0.05f), b.getCentreX(), b.getY(), skc::mapBg.interpolatedWith (crimson(), 0.12f), b.getCentreX(), b.getBottom(), false);
    g.setGradientFill (grad);
    grimoire::fillBox (g, b, 3.0f);

    // a summoning circle behind the plugins, turning very slowly: two rings, a seven-point star, the sources' sigils
    {
        const juce::Point<float> c (602.0f, 108.0f);
        const float R = 76.0f, a0 = t * 0.03f;
        g.setColour (gold().withAlpha (0.07f));
        g.drawEllipse (c.x - R, c.y - R, 2.0f * R, 2.0f * R, 1.0f);
        g.drawEllipse (c.x - R + 16.0f, c.y - R + 16.0f, 2.0f * R - 32.0f, 2.0f * R - 32.0f, 0.8f);
        juce::Path star;
        for (int i = 0; i <= 7; ++i)
        {
            const float a = -a0 * 1.5f + (float) ((i * 3) % 7) / 7.0f * juce::MathConstants<float>::twoPi;
            const juce::Point<float> q (c.x + (R - 16.0f) * std::sin (a), c.y - (R - 16.0f) * std::cos (a));
            if (i == 0) star.startNewSubPath (q); else star.lineTo (q);
        }
        g.setColour (crimson().withAlpha (0.07f));
        g.strokePath (star, juce::PathStrokeType (0.8f));
        for (int i = 0; i < 12; ++i)
        {
            const float a = a0 + (float) i / 12.0f * juce::MathConstants<float>::twoPi;
            const juce::Point<float> q (c.x + (R - 8.0f) * std::sin (a), c.y - (R - 8.0f) * std::cos (a));
            sk::sigilui::draw (g, kSourceNames[(i * 2) % kNumSources], juce::Rectangle<float> (q.x - 6.0f, q.y - 6.0f, 12.0f, 12.0f), gold().withAlpha (0.10f), 0.7f);
        }
    }

    // the hunger: the more the threads pull, the redder the foot of the stage, pulsing on the beat
    float pull = 0.0f;
    for (auto& th : typed.threads()) pull += std::abs (th.amount * valueOf (th.src));
    const float hunger = juce::jlimit (0.0f, 1.0f, pull / 2.5f);
    const double beat = shared != nullptr ? shared->beat : 0.0;
    const float pulse = std::pow (1.0f - (float) (beat - std::floor (beat)), 3.0f);
    if (hunger > 0.01f)
    {
        g.setGradientFill (juce::ColourGradient (crimson().withAlpha (0.0f), 0.0f, b.getBottom() - 90.0f,
                                                 crimson().withAlpha ((0.10f + 0.22f * hunger) * (0.6f + 0.4f * pulse)), 0.0f, b.getBottom(), false));
        grimoire::fillBox (g, b, 3.0f);
    }

    // embers rising from the foot, more of them as the hunger grows
    const int embers = 14 + (int) (26.0f * hunger);
    for (int i = 0; i < embers; ++i)
    {
        const float h1 = std::fmod ((float) i * 0.6180339f, 1.0f), h2 = std::fmod ((float) i * 0.4142135f + 0.3f, 1.0f), h3 = std::fmod ((float) i * 0.7320508f + 0.1f, 1.0f);
        const float speed = 6.0f + 14.0f * h2;
        const float y = b.getBottom() - std::fmod (t * speed + h3 * (b.getHeight() + 20.0f), b.getHeight() + 20.0f);
        const float x = 330.0f + h1 * 520.0f + 5.0f * std::sin (t * (0.6f + h2) + (float) i);
        const float life = juce::jlimit (0.0f, 1.0f, (y - b.getY()) / b.getHeight());
        g.setColour ((h2 > 0.5f ? flameCol() : crimson()).withAlpha (life * (0.25f + 0.35f * h3)));
        const float r = 0.6f + 1.0f * h3;
        g.fillEllipse (x - r, y - r, 2.0f * r, 2.0f * r);
    }
    endClip (g);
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
    shared->openPicker = [this] (int s, uint64_t target, int ear) { openPicker (s, target, ear); };
    shared->openThreadMenu = [this] (int t, juce::Component* from, juce::Point<float> at) { openThreadMenu (t, from, at); };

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
        if (threads != nullptr) threads->repaint();   // the needles ride the bars
        if ((++artTick & 1) == 0) repaint (20, kPosterY - 4, 860, 84);   // the cards' living pictures, at 15 frames a second
    };

    // ---- the cards: three small, one big
    auto art = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box)
        {
            const auto c = box.getCentre();
            const float t = (float) nowSec();
            if (which == 0)
            {
                // the control bar, tilting with Macro 1; eight strings hang from it, bright as their macros
                const float tilt = (typed.getParam (pMacro1) / 100.0f - 0.5f) * 0.25f + 0.03f * std::sin (t * 0.9f);
                const float ca = std::cos (tilt), sa = std::sin (tilt);
                auto rot = [&] (float x, float y) { return juce::Point<float> (c.x + x * ca - y * sa, c.y - 8.0f + x * sa + y * ca); };
                for (int m = 0; m < 8; ++m)
                {
                    const float v = typed.getParam (pMacro1 + m) / 100.0f;
                    const auto top = rot (-28.0f + (float) m * 8.0f, 0.0f);
                    juce::Path sp;
                    sp.startNewSubPath (top);
                    const float sway = 2.0f * std::sin (t * 1.7f + (float) m);
                    sp.quadraticTo (top.x + sway, top.y + 10.0f, top.x + sway * 0.5f, box.getBottom() - 2.0f);
                    glowStroke (g, sp, gold().withAlpha (0.2f + 0.75f * v), 0.8f, v);
                }
                juce::Path bar;
                bar.startNewSubPath (rot (-32.0f, 0.0f)); bar.lineTo (rot (32.0f, 0.0f));
                bar.startNewSubPath (rot (0.0f, -10.0f)); bar.lineTo (rot (0.0f, 8.0f));
                glowStroke (g, bar, gold(), 2.2f, 0.6f);
            }
            else if (which == 1)
            {
                // four cords from a knot, trembling with the chosen source, sparks running out along them
                const int sel = shared != nullptr ? shared->sel : 0;
                const float act = std::abs (valueOf (sel));
                const juce::Point<float> a (c.x - 34.0f, c.y);
                for (int i = 0; i < 4; ++i)
                {
                    const float ey = c.y - 13.0f + (float) i * 8.7f, wob = 2.2f * act * std::sin (t * 9.0f + (float) i * 1.3f);
                    juce::Path p;
                    p.startNewSubPath (a);
                    p.cubicTo (a.x + 20.0f, a.y, c.x + 6.0f, ey + wob, c.x + 34.0f, ey);
                    glowStroke (g, p, gold().withAlpha (0.55f + 0.4f * act), 1.0f, 0.4f + 0.6f * act);
                    glowDot (g, p.getPointAlongPath (p.getLength() * std::fmod (t * (0.3f + 0.6f * act) + (float) i * 0.27f, 1.0f)), 1.0f, gold(), 0.4f + 0.6f * act);
                }
                g.setColour (crimson().brighter (0.3f));
                g.fillEllipse (a.x - 3.0f, a.y - 3.0f, 6.0f, 6.0f);
            }
            else if (which == 2)
            {
                // what Puppeteer hears: the follower in gold, the hits in red, scrolling
                const auto r = juce::Rectangle<float> (c.x - 56.0f, c.y - 14.0f, 112.0f, 28.0f);
                const auto fol = picture (srcFollower, r, false, 64), hit = picture (srcTransient, r, false, 64);
                if (fol.ok) { fillUnder (g, fol, r, gold(), 0.25f); glowStroke (g, fol.line, gold(), 1.1f, 0.8f); glowDot (g, fol.head, 1.3f, gold()); }
                if (hit.ok) glowStroke (g, hit.line, crimson().brighter (0.3f), 0.9f, 0.7f);
            }
            else
            {
                // the chosen source's sigil, breathing with it between two candles
                const int sel = shared != nullptr ? shared->sel : 0;
                const float v = std::abs (valueOf (sel));
                const float sz = juce::jmin (box.getHeight() - 6.0f, 34.0f) * (0.92f + 0.12f * v);
                g.setColour (crimson().withAlpha (0.10f + 0.18f * v));
                g.fillEllipse (c.x - sz * 0.8f, c.y - sz * 0.8f, sz * 1.6f, sz * 1.6f);
                g.setColour (gold().withAlpha (0.35f));
                g.drawEllipse (c.x - sz * 0.62f, c.y - sz * 0.62f, sz * 1.24f, sz * 1.24f, 0.8f);
                sk::sigilui::draw (g, kSourceNames[sel], juce::Rectangle<float> (c.x - sz * 0.5f, c.y - sz * 0.5f, sz, sz), juce::Colour (0xffffd27a).interpolatedWith (crimson(), 0.3f * v), 1.3f);
                candle (g, c.x - sz - 14.0f, c.y + 8.0f, 11.0f, 0.75f + 0.25f * v, 1.0f);
                candle (g, c.x + sz + 14.0f, c.y + 8.0f, 11.0f, 0.75f + 0.25f * v, 2.0f);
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

    enableLightMode();   // the light mode key (SkLight.h)
    finish();
    select (sel);
}

PuppeteerEditor::~PuppeteerEditor()
{
    menu.reset();
    picker.reset();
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

void PuppeteerEditor::openPicker (int source, uint64_t target, int ear)
{
    if (typed.isLearning()) typed.cancelLearn();
    juce::Component::SafePointer<PuppeteerEditor> safe (this);
    picker = std::make_unique<pptui::Picker> (typed, juce::jlimit (0, kNumSources - 1, source), target, ear,
                                              [safe] { if (safe != nullptr) juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->closePicker(); }); });
    addAndMakeVisible (*picker);
    picker->setBounds (getLocalBounds());
    picker->toFront (true);
}

void PuppeteerEditor::closePicker()
{
    picker.reset();
    if (threads != nullptr) threads->repaint();
    if (panel != nullptr) panel->repaint();
}

void PuppeteerEditor::openThreadMenu (int thread, juce::Component* from, juce::Point<float> at)
{
    juce::Component::SafePointer<PuppeteerEditor> safe (this);
    const auto here = from != nullptr ? getLocalPoint (from, at) : at;
    menu = std::make_unique<pptui::ThreadMenu> (typed, thread, here,
                                                [safe] { if (safe != nullptr) juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->closeThreadMenu(); }); });
    addAndMakeVisible (*menu);
    menu->setBounds (getLocalBounds());
    menu->toFront (true);
}

void PuppeteerEditor::closeThreadMenu()
{
    menu.reset();
    if (threads != nullptr) threads->repaint();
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
