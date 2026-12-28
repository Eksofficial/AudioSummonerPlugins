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
        // the attractor's trail
        static constexpr int kTrail = 90;
        float chaosX[kTrail] {}, chaosY[kTrail] {};
        int cpos = 0, cfill = 0;
    };
    Shared* shared = nullptr;   // one editor at a time owns it (set in the constructor)

    float valueOf (int s) { return shared != nullptr && shared->have ? shared->v.value[s] : 0.0f; }
    bool isPeriodic (int s) { return s >= srcLfo && s < srcLfo + 6; }

    int threadCount (const PuppeteerProcessor& p, int src)
    {
        int n = 0;
        for (auto& t : p.threads()) if (t.src == src) ++n;
        return n;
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

    // ---- this window's own colours: two paper tones, and one red that means "waiting" or "missing"
    bool dayLook() { return sk::lightmode::on(); }
    juce::Colour red()      { return dayLook() ? juce::Colour (0xffb03a24) : juce::Colour (0xffd85a44); }
    juce::Colour hot()      { return dayLook() ? gold() : juce::Colour (0xffffd27a); }             // the moving part of a drawing
    juce::Colour outerFill(){ return dayLook() ? juce::Colour (sk::gm::kLight.card) : juce::Colour (0xff1e2126); }
    juce::Colour boxFill()  { return dayLook() ? juce::Colour (sk::gm::kLight.panel) : juce::Colour (0xff24282e); }
    juce::Colour trackCol() { return dayLook() ? juce::Colour (sk::gm::kLight.track) : juce::Colour (0xff363b43); }
    juce::Colour edgeCol()  { return dayLook() ? juce::Colour (sk::gm::kLight.gold).withAlpha (0.45f) : juce::Colour (0xff3e444d); }
    juce::Font head (float h)  { return grimoire::display (h); }
    juce::Font small (float h) { return grimoire::italic (h); }

    // a source's name in this window (the parameter lists keep "Transient": sessions and automation know it by that)
    juce::String srcName (int s) { return s == srcTransient ? juce::String ("Hits") : juce::String (kSourceNames[juce::jlimit (0, kNumSources - 1, s)]); }

    void cutBox (juce::Graphics& g, juce::Rectangle<float> r, float c, juce::Colour fill, juce::Colour line, float w = 1.0f)
    {
        g.setColour (fill); g.fillPath (sk::gm::cut (r, c));
        g.setColour (line); g.strokePath (sk::gm::cut (r.reduced (w * 0.5f), c), juce::PathStrokeType (w));
    }
    void words (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Font f, juce::Colour c, juce::Justification j = juce::Justification::centredLeft, float squeeze = 0.8f)
    {
        g.setFont (f); g.setColour (c);
        g.drawFittedText (t, r.toNearestInt(), j, 1, squeeze);
    }
    void dot (juce::Graphics& g, juce::Point<float> p, float r, juce::Colour c) { g.setColour (c); g.fillEllipse (p.x - r, p.y - r, 2.0f * r, 2.0f * r); }
    float widthOf (const juce::Font& f, const juce::String& t) { return juce::GlyphArrangement::getStringWidth (f, t); }
    void panelHead (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t, const juce::String& right = {})
    {
        sk::gm::diamond (g, { r.getX() + 17.0f, r.getY() + 17.0f }, 4.0f, gold());
        words (g, t, { r.getX() + 28.0f, r.getY() + 6.0f, r.getWidth() * 0.62f, 22.0f }, head (17.0f), skc::text);
        if (right.isNotEmpty()) words (g, right, { r.getRight() - 170.0f, r.getY() + 7.0f, 156.0f, 20.0f }, small (12.5f), skc::dim, juce::Justification::centredRight);
    }
    void cross (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col)
    {
        g.setColour (col);
        g.drawLine (c.x - r, c.y - r, c.x + r, c.y + r, 1.3f); g.drawLine (c.x + r, c.y - r, c.x - r, c.y + r, 1.3f);
    }

    // a choice: its name above, the value between two arrows; a click on the value itself opens the whole list
    class ChoiceStep : public juce::Component, public juce::SettableTooltipClient,
                       private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
    {
    public:
        ChoiceStep (sk::SkProcessorBase& p, int paramIndex, const juce::String& labelText)
            : proc (p), idx (paramIndex), label (labelText)
        {
            setTooltip (p.paramHelp (paramIndex));
            sk::help::setTipTitle (*this, labelText);
            proc.state->addParameterListener (proc.info (idx).id, this);
        }
        ~ChoiceStep() override { proc.state->removeParameterListener (proc.info (idx).id, this); cancelPendingUpdate(); }
        void setDimmed (bool d, const juce::String& why) { if (d != dimmed) { dimmed = d; note = why; setAlpha (d ? skc::dimmedAlpha (0.45f) : 1.0f); repaint(); } }
        void paint (juce::Graphics& g) override
        {
            words (g, label, { 0.0f, 0.0f, (float) getWidth(), 15.0f }, skc::sans (11.5f), skc::dim);
            const auto box = juce::Rectangle<float> (0.0f, 17.0f, (float) getWidth(), (float) getHeight() - 17.0f);
            cutBox (g, box, 4.0f, dayLook() ? boxFill() : juce::Colour (0xff16181c), hover && ! dimmed ? gold() : edgeCol());
            for (int side = 0; side < 2; ++side)
            {
                const float x = side == 0 ? box.getX() + 9.0f : box.getRight() - 9.0f, d = side == 0 ? 1.0f : -1.0f, cy = box.getCentreY();
                juce::Path ch;
                ch.startNewSubPath (x + d * 2.5f, cy - 3.5f); ch.lineTo (x - d * 1.5f, cy); ch.lineTo (x + d * 2.5f, cy + 3.5f);
                g.setColour (hover && zone (hoverX) == side ? gold() : skc::dim);
                g.strokePath (ch, juce::PathStrokeType (1.3f));
            }
            words (g, dimmed ? note : text (cur()), box.reduced (17.0f, 0.0f), skc::sans (11.5f, true), skc::text, juce::Justification::centred, 0.7f);
        }
        void mouseMove (const juce::MouseEvent& e) override { hover = true; hoverX = e.x; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (dimmed) return;
            const int n = proc.info (idx).numChoices, z = zone (e.x);
            if (z == 0) proc.setParamFromUi (idx, (float) ((cur() + n - 1) % n));
            else if (z == 1) proc.setParamFromUi (idx, (float) ((cur() + 1) % n));
            else
            {
                juce::PopupMenu m;
                m.setLookAndFeel (&getLookAndFeel());
                for (int i = 0; i < n; ++i) m.addItem (i + 1, text (i), true, i == cur());
                juce::Component::SafePointer<ChoiceStep> safe (this);
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withInitiallySelectedItem (cur() + 1), [safe] (int r) { if (safe != nullptr && r > 0) safe->proc.setParamFromUi (safe->idx, (float) (r - 1)); });
            }
            repaint();
        }
    private:
        int cur() const { return juce::jlimit (0, proc.info (idx).numChoices - 1, (int) std::lround (proc.getParam (idx))); }
        int zone (int x) const { return x < 24 ? 0 : x > getWidth() - 24 ? 1 : 2; }
        juce::String text (int i) const
        {
            const juce::String t (proc.info (idx).choices[i]);
            return t == "Bipolar" ? juce::String ("Both ways") : t == "Unipolar" ? juce::String ("Only up") : t == "Transient" ? juce::String ("Hits") : t;
        }
        void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
        void handleAsyncUpdate() override { repaint(); }
        sk::SkProcessorBase& proc;
        int idx;
        juce::String label, note;
        bool hover = false, dimmed = false;
        int hoverX = 0;
    };

    // a switch in the same shape: its name above, a key with a diamond and the word On or Off
    class SwitchStep : public juce::Component, public juce::SettableTooltipClient,
                       private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
    {
    public:
        SwitchStep (sk::SkProcessorBase& p, int paramIndex, const juce::String& labelText) : proc (p), idx (paramIndex), label (labelText)
        {
            setTooltip (p.paramHelp (paramIndex));
            sk::help::setTipTitle (*this, labelText);
            proc.state->addParameterListener (proc.info (idx).id, this);
        }
        ~SwitchStep() override { proc.state->removeParameterListener (proc.info (idx).id, this); cancelPendingUpdate(); }
        void paint (juce::Graphics& g) override
        {
            const bool on = proc.getParam (idx) > 0.5f;
            words (g, label, { 0.0f, 0.0f, (float) getWidth(), 15.0f }, skc::sans (11.5f), skc::dim);
            const auto box = juce::Rectangle<float> (0.0f, 18.0f, 37.0f, 19.0f);
            cutBox (g, box, 4.5f, on ? gold() : (dayLook() ? boxFill() : juce::Colour (0xff16181c)), on || hover ? gold() : edgeCol());
            sk::gm::diamond (g, { on ? box.getRight() - 10.0f : box.getX() + 10.0f, box.getCentreY() }, 5.5f, on ? sk::gm::hand::keyInk (true) : skc::dim);
            words (g, on ? "On" : "Off", { 45.0f, 18.0f, 50.0f, 19.0f }, skc::sans (11.5f, true), skc::text);
        }
        void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
        void mouseDown (const juce::MouseEvent&) override { proc.setParamFromUi (idx, proc.getParam (idx) > 0.5f ? 0.0f : 1.0f); repaint(); }
    private:
        void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
        void handleAsyncUpdate() override { repaint(); }
        sk::SkProcessorBase& proc;
        int idx;
        juce::String label;
        bool hover = false;
    };

    // the window's two big keys
    class BigKey : public juce::Button
    {
    public:
        explicit BigKey (float size) : juce::Button ("key"), h (size) {}
        void set (const juce::String& t, bool filled, bool waiting) { if (t != getButtonText() || filled != full || waiting != wait) { setButtonText (t); full = filled; wait = waiting; repaint(); } }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            auto r = getLocalBounds().toFloat().reduced (0.5f).withTrimmedBottom (1.0f);
            if (down) r = r.translated (0.0f, 0.8f);
            const auto c = wait ? red() : gold();
            cutBox (g, r, 7.0f, full ? (over ? c.brighter (0.1f) : c) : (over ? boxFill().brighter (0.06f) : boxFill()), over && full ? c.brighter (0.3f) : c, 1.2f);
            words (g, getButtonText(), r.reduced (8.0f, 0.0f), head (wait ? h - 3.5f : h), wait ? juce::Colour (0xfffff4ec) : full ? sk::gm::hand::keyInk (true) : skc::text, juce::Justification::centred, 0.7f);
        }
    private:
        float h;
        bool full = false, wait = false;
    };
}

//==============================================================================
namespace pptui
{
    // ---- 1: what moves. Eight macro dials (they are their own tiles) and the seventeen other sources, each with its movement running
    class SourcePanel : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit SourcePanel (PuppeteerProcessor& p) : proc (p) {}

        // the rows of tiles under the macros: their name, the first source and how many
        struct RowOf { const char* name; int y; std::array<int, 6> s; };
        static const std::array<RowOf, 3>& rowsOf()
        {
            static const std::array<RowOf, 3> r { { { "Shapes", 95, { srcLfo, srcLfo + 1, srcLfo + 2, srcLfo + 3, srcSteps, srcSteps + 1 } },
                                                    { "From sound", 153, { srcFollower, srcTransient, srcListen, srcListen + 1, srcListen + 2, srcListen + 3 } },
                                                    { "Chance and math", 211, { srcRandom, srcRandom + 1, srcChaos, srcMath, srcMath + 1, -1 } } } };
            return r;
        }
        juce::Rectangle<float> cell (int s) const
        {
            if (s < srcLfo) return { 11.0f + (float) s * 42.4f, 46.0f, 42.0f, 47.0f };
            for (auto& r : rowsOf())
                for (int i = 0; i < 6; ++i)
                    if (r.s[(size_t) i] == s) return { 12.0f + (float) i * 56.6f, (float) r.y + 15.0f, 53.0f, 39.0f };
            return {};
        }
        // the part of a tile that moves by itself
        juce::Rectangle<float> trace (int s) const { return cell (s).reduced (6.0f, 0.0f).withTrimmedTop (19.0f).withTrimmedBottom (5.0f); }
        void repaintLive()
        {
            for (int s = srcLfo; s < kNumSources; ++s) repaint (trace (s).expanded (4.0f, 4.0f).getSmallestIntegerContainer());
            for (int m = 0; m < 8; ++m) if (const float v = proc.getParam (pMacro1 + m); v != seen[(size_t) m]) { seen[(size_t) m] = v; repaint (cell (m).getSmallestIntegerContainer()); }
        }

        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            sk::gm::hand::card (g, b.reduced (1.0f), 10.0f, outerFill(), false);
            panelHead (g, b, "1   Pick what moves");
            words (g, "Macros", { 13.0f, 30.0f, 120.0f, 15.0f }, small (12.5f), skc::dim);
            for (auto& r : rowsOf()) words (g, r.name, { 13.0f, (float) r.y, 200.0f, 14.0f }, small (12.5f), skc::dim);

            for (int s = 0; s < kNumSources; ++s) connected[(size_t) s] = threadCount (proc, s) > 0;
            const auto clip = g.getClipBounds().toFloat();
            for (int s = 0; s < kNumSources; ++s) if (cell (s).expanded (3.0f).intersects (clip)) { if (s < srcLfo) macro (g, s); else tile (g, s); }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            drag = -1;
            const int s = at (e.position);
            if (s < 0) return;
            if (shared != nullptr && shared->select) shared->select (s);
            if (s < srcLfo)
            {
                drag = s; start = proc.getParam (pMacro1 + s);
                if (auto* p = param()) p->beginChangeGesture();
            }
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (auto* p = param())
                p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (0.0f, 100.0f, start + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) * (e.mods.isShiftDown() ? 0.12f : 0.6f))));
        }
        void mouseUp (const juce::MouseEvent&) override { if (auto* p = param()) p->endChangeGesture(); drag = -1; }
        void mouseDoubleClick (const juce::MouseEvent& e) override { if (const int s = at (e.position); s >= 0 && s < srcLfo) proc.setParamFromUi (pMacro1 + s, 0.0f); }
        void mouseMove (const juce::MouseEvent& e) override
        {
            const int h = at (e.position);
            if (h == hover) return;
            hover = h; setTooltip (h >= 0 ? tip (h) : juce::String()); repaint();
            setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    private:
        int at (juce::Point<float> p) const { for (int s = 0; s < kNumSources; ++s) if (cell (s).contains (p)) return s; return -1; }
        static juce::String tip (int s)
        {
            const auto n = srcName (s);
            if (s < srcLfo) return n + ": a dial you turn or automate. Everything connected to it follows. Drag up and down, double-click for 0.";
            if (s < srcSteps) return n + ": a wave that goes round, in time with the song or free.";
            if (s < srcFollower) return n + ": a row of up to 16 steps that you draw.";
            if (s == srcFollower) return "Follower: goes up and down with the loudness of the track Puppeteer sits on.";
            if (s == srcTransient) return "Hits: jumps at each hit on the track Puppeteer sits on, then falls.";
            if (s >= srcListen) return n + ": follows a signal that another Audio Summoner plugin gives, like its level.";
            if (s < srcChaos) return n + ": new values by chance, in time or free.";
            if (s == srcChaos) return "Chaos: wanders and never repeats.";
            return n + ": two sources combined into one.";
        }
        bool learning (int s) const { return proc.isLearning() && proc.learnSource() == s; }
        void back (juce::Graphics& g, juce::Rectangle<float> r, int s, bool always)
        {
            const bool on = shared != nullptr && shared->sel == s, hov = s == hover;
            if (! on && ! hov && ! always) return;
            const auto line = learning (s) ? red() : on ? gold() : hov ? skc::dim : edgeCol();
            cutBox (g, r, 4.5f, on ? outerFill().interpolatedWith (gold(), dayLook() ? 0.25f : 0.22f) : boxFill(), line, on || learning (s) ? 1.4f : 1.0f);
        }
        void macro (juce::Graphics& g, int m)
        {
            const auto r = cell (m);
            const float v = proc.getParam (pMacro1 + m) / 100.0f, a0 = -2.356f, a1 = 2.356f, R = 11.0f, at = a0 + (a1 - a0) * v;
            const juce::Point<float> c (r.getCentreX(), r.getY() + 17.0f);
            const bool used = connected[(size_t) m];
            back (g, r, m, false);
            juce::Path tr, vp;
            tr.addCentredArc (c.x, c.y, R, R, 0.0f, a0, a1, true); g.setColour (trackCol()); g.strokePath (tr, juce::PathStrokeType (2.4f));
            if (v > 0.002f) { vp.addCentredArc (c.x, c.y, R, R, 0.0f, a0, at, true); g.setColour (gold()); g.strokePath (vp, juce::PathStrokeType (2.6f)); }
            dot (g, { c.x + R * std::sin (at), c.y - R * std::cos (at) }, 2.3f, dayLook() ? skc::text : hot());
            words (g, juce::String (m + 1), juce::Rectangle<float> (20.0f, 16.0f).withCentre (c), skc::sans (11.0f, true), skc::text, juce::Justification::centred);
            words (g, juce::String ((int) std::lround (v * 100.0f)) + " %", { r.getX(), r.getBottom() - 16.0f, r.getWidth(), 14.0f }, skc::sans (9.5f), used ? skc::text : skc::dim, juce::Justification::centred);
            if (used) dot (g, { r.getRight() - 6.5f, r.getY() + 6.0f }, 2.3f, gold());
        }
        void tile (juce::Graphics& g, int s)
        {
            const auto r = cell (s);
            const bool on = shared != nullptr && shared->sel == s, used = connected[(size_t) s];
            back (g, r, s, true);
            words (g, srcName (s), { r.getX() + 6.0f, r.getY() + 3.0f, r.getWidth() - (used ? 16.0f : 9.0f), 15.0f }, skc::sans (10.5f, on || used), on || used ? skc::text : skc::dim, juce::Justification::centredLeft, 0.75f);
            if (used) dot (g, { r.getRight() - 6.5f, r.getY() + 7.0f }, 2.3f, gold());
            const auto box = trace (s);
            if (s >= srcListen && proc.ear (s - srcListen).target == 0) { g.setColour (skc::dim.withAlpha (0.5f)); g.fillRect (box.getX(), box.getBottom() - 1.0f, box.getWidth(), 1.0f); return; }
            const auto pic = picture (s, box, srcBipolar (proc, s), 48);
            if (! pic.ok) return;
            const auto c = on || used ? gold() : skc::dim;
            g.setColour (c.withAlpha (on || used ? 1.0f : 0.8f));
            g.strokePath (pic.line, juce::PathStrokeType (on || used ? 1.2f : 0.9f, juce::PathStrokeType::curved));
            dot (g, pic.head, 1.9f, on || used ? hot() : skc::dim);
        }
        juce::RangedAudioParameter* param() const { return drag >= 0 ? proc.state->getParameter (proc.info (pMacro1 + drag).id) : nullptr; }
        PuppeteerProcessor& proc;
        std::array<bool, kNumSources> connected {};
        std::array<float, 8> seen {};
        int hover = -1, drag = -1;
        float start = 0.0f;
    };

    // the step sequencer's bars: drag across them to draw (double-click a bar for 0)
    class StepBars : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        StepBars (PuppeteerProcessor& p, int which) : proc (p), k (which)
        {
            setTooltip ("Drag across the bars to draw the steps (-100..100 %). Double-click a bar for 0. The lit bar is the step playing now.");
            sk::help::setTipTitle (*this, "The steps");
        }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const int len = (int) std::lround (proc.getParam (stepP (k, sLen)));
            const float w = b.getWidth() / 16.0f, mid = b.getHeight() * 0.5f;
            const float pos = shared != nullptr && shared->have ? shared->v.stepPos[k] : -1.0f;
            const int playing = pos >= 0.0f ? juce::jlimit (0, len - 1, (int) (pos * (float) len)) : -1;
            const auto lit = juce::Colour (0xffffd27a);
            cutBox (g, b, 5.0f, juce::Colour (dayLook() ? sk::gm::kLight.well : 0xff100d0d), edgeCol());
            g.setColour (lit.withAlpha (0.25f)); g.fillRect (4.0f, mid, b.getWidth() - 8.0f, 1.0f);
            for (int s = 0; s < 16; ++s)
            {
                const float v = proc.getParam (stepP (k, s)) / 100.0f, y1 = mid - v * (mid - 6.0f);
                const auto bar = juce::Rectangle<float>::leftTopRightBottom ((float) s * w + 2.5f, juce::jmin (mid, y1), (float) (s + 1) * w - 2.5f, juce::jmax (mid, y1) + 1.0f);
                g.setColour (lit.withAlpha (s >= len ? 0.10f : s == playing ? 0.75f : 0.28f)); g.fillRect (bar);
                if (s < len) { g.setColour (s == playing ? juce::Colour (0xfffff4d8) : lit); g.fillRect (bar.getX(), y1 - 1.0f, bar.getWidth(), 2.0f); }
            }
        }
        void mouseDown (const juce::MouseEvent& e) override { draw (e); }
        void mouseDrag (const juce::MouseEvent& e) override { draw (e); }
        void mouseUp (const juce::MouseEvent&) override { endAll(); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { proc.setParamFromUi (stepP (k, stepAt (e)), 0.0f); repaint(); }
    private:
        int stepAt (const juce::MouseEvent& e) const { return juce::jlimit (0, 15, (int) (e.position.x / ((float) getWidth() / 16.0f))); }
        void draw (const juce::MouseEvent& e)
        {
            const int s = stepAt (e);
            const float mid = (float) getHeight() * 0.5f;
            const float v = juce::jlimit (-100.0f, 100.0f, std::round ((mid - e.position.y) / (mid - 6.0f) * 100.0f));
            if (auto* p = proc.state->getParameter (proc.info (stepP (k, s)).id))
            {
                if (! open[(size_t) s]) { p->beginChangeGesture(); open[(size_t) s] = true; }
                p->setValueNotifyingHost (p->convertTo0to1 (v));
            }
            repaint();
        }
        void endAll()
        {
            for (int s = 0; s < 16; ++s)
                if (open[(size_t) s]) { if (auto* p = proc.state->getParameter (proc.info (stepP (k, s)).id)) p->endChangeGesture(); open[(size_t) s] = false; }
        }
        PuppeteerProcessor& proc;
        int k;
        std::array<bool, 16> open {};
    };

    // the chosen source's screen: one round of it (or its last four seconds), where it is now, and a red mark for each connection with an offset of its own
    class Scope : public juce::Component
    {
    public:
        explicit Scope (PuppeteerProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const auto lit = juce::Colour (0xffffd27a), rd = juce::Colour (0xffe0604a);
            cutBox (g, b, 5.0f, juce::Colour (dayLook() ? sk::gm::kLight.well : 0xff100d0d), edgeCol());
            if (shared == nullptr) return;
            const int s = shared->sel;
            const bool bi = srcBipolar (proc, s);
            const auto scr = b.reduced (6.0f, 7.0f);
            for (int i = 1; i < 8; ++i) { g.setColour (lit.withAlpha (i % 2 == 0 ? 0.14f : 0.07f)); g.fillRect (scr.getX() + scr.getWidth() * (float) i / 8.0f, scr.getY(), 1.0f, scr.getHeight()); }
            g.setColour (lit.withAlpha (0.22f)); g.fillRect (scr.getX(), bi ? scr.getCentreY() : scr.getBottom(), scr.getWidth(), 1.0f);
            const auto pic = picture (s, scr, bi, Shared::kHist);
            if (! pic.ok) return;
            fillUnder (g, pic, scr, lit, 0.16f);
            glowStroke (g, pic.line, lit, 1.4f, 0.8f);
            if (isPeriodic (s))
            {
                const int k = s - srcLfo;
                const double cyc = shared->v.cyc[k];
                for (auto& t : proc.threads())
                {
                    if (t.src != s || std::abs (t.phase) < 0.001f) continue;
                    const double c = cyc + (double) t.phase, f = c - std::floor (c);
                    const float x = scr.getX() + (float) f * scr.getWidth(), val = sk::link::evalPeriodic (shared->v.defs[k], c);
                    const float y = bi ? scr.getCentreY() - val * scr.getHeight() * 0.5f : scr.getBottom() - val * scr.getHeight();
                    dot (g, { x, y }, 2.6f, rd);
                }
            }
            glowDot (g, pic.head, 2.6f, lit);
        }
    private:
        PuppeteerProcessor& proc;
    };

    // a macro's own big dial
    class BigDial : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        BigDial (PuppeteerProcessor& p, int macro) : proc (p), m (macro)
        {
            setTooltip ("Drag up and down, double-click for 0. Every knob connected to it moves along. Your host can automate it too.");
            sk::help::setTipTitle (*this, srcName (macro));
        }
        void paint (juce::Graphics& g) override
        {
            const float v = proc.getParam (pMacro1 + m) / 100.0f, a0 = -2.356f, at = a0 + 4.712f * v, R = 47.0f;
            const juce::Point<float> c ((float) getWidth() * 0.5f, 66.0f);
            juce::Path tr, vp;
            tr.addCentredArc (c.x, c.y, R, R, 0.0f, a0, 2.356f, true); g.setColour (trackCol()); g.strokePath (tr, juce::PathStrokeType (5.0f));
            if (v > 0.002f) { vp.addCentredArc (c.x, c.y, R, R, 0.0f, a0, at, true); g.setColour (gold()); g.strokePath (vp, juce::PathStrokeType (5.4f)); }
            dot (g, { c.x + R * std::sin (at), c.y - R * std::cos (at) }, 4.2f, dayLook() ? skc::text : hot());
            words (g, juce::String ((int) std::lround (v * 100.0f)) + " %", juce::Rectangle<float> (90.0f, 34.0f).withCentre (c), head (24.0f), skc::text, juce::Justification::centred);
            const int n = threadCount (proc, m);
            words (g, n == 0 ? "Nothing follows it yet" : juce::String (n) + (n == 1 ? " knob follows it" : " knobs follow it"),
                   { 0.0f, 130.0f, (float) getWidth(), 18.0f }, small (13.5f), skc::dim, juce::Justification::centred);
        }
        void mouseDown (const juce::MouseEvent&) override { start = proc.getParam (pMacro1 + m); if (auto* p = param()) p->beginChangeGesture(); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (auto* p = param()) p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (0.0f, 100.0f, start + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) * (e.mods.isShiftDown() ? 0.1f : 0.5f))));
            repaint();
        }
        void mouseUp (const juce::MouseEvent&) override { if (auto* p = param()) p->endChangeGesture(); }
        void mouseDoubleClick (const juce::MouseEvent&) override { proc.setParamFromUi (pMacro1 + m, 0.0f); }
    private:
        juce::RangedAudioParameter* param() const { return proc.state->getParameter (proc.info (pMacro1 + m).id); }
        PuppeteerProcessor& proc;
        int m;
        float start = 0.0f;
    };

    // ---- under it: the picked source's own settings, and nobody else's
    class SettingsPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit SettingsPanel (PuppeteerProcessor& p) : proc (p), scope (p)
        {
            addAndMakeVisible (scope);
            panes.resize ((size_t) kNumSources);
            for (int s = 0; s < kNumSources; ++s) make (s);
            startTimerHz (8);
        }
        void show (int s)
        {
            cur = juce::jlimit (0, kNumSources - 1, s);
            for (int i = 0; i < kNumSources; ++i) for (auto& c : panes[(size_t) i].items) c.c->setVisible (i == cur);
            scope.setVisible (cur >= srcLfo && ! isSteps (cur));
            timerCallback();
            resized();
            repaint();
        }
        void resized() override
        {
            scope.setBounds (12, 32, getWidth() - 24, 72);
            const int cw = (getWidth() - 24 - 24) / 3;
            for (auto& it : panes[(size_t) cur].items)
                if (it.col < 0) it.c->setBounds (12, 32, getWidth() - 24, it.h);
                else it.c->setBounds (12 + it.col * (cw + 12), 114 + it.row * 54, it.span * cw + (it.span - 1) * 12, it.h);
        }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            sk::gm::hand::card (g, b.reduced (1.0f), 10.0f, outerFill(), false);
            panelHead (g, b, srcName (cur), cur < srcLfo ? "turn it here or automate it" : "its own settings");
            if (const auto n = panes[(size_t) cur].note; n.isNotEmpty())
            {
                g.setColour (skc::dim); g.setFont (small (13.0f));
                g.drawFittedText (n, juce::Rectangle<int> (12, panes[(size_t) cur].noteY, getWidth() - 24, 36), juce::Justification::topLeft, 2, 0.9f);
            }
        }
        void repaintLive()
        {
            if (scope.isVisible()) scope.repaint();
            for (auto& c : panes[(size_t) cur].items) if (c.col < 0) c.c->repaint();
        }
    private:
        struct Item { std::unique_ptr<juce::Component> c; int col, row, span, h; };
        struct Pane { std::vector<Item> items; juce::String note; int noteY = 176; int syncParam = -1; sk::ui::Row* free = nullptr; ChoiceStep* locked = nullptr; };
        static bool isSteps (int s) { return s >= srcSteps && s < srcSteps + 2; }

        void add (int s, std::unique_ptr<juce::Component> c, int col, int row, int h, int span = 1) { addChildComponent (*c); panes[(size_t) s].items.push_back ({ std::move (c), col, row, span, h }); }
        ChoiceStep* pick (int s, int param, const char* label, int col, int row) { auto c = std::make_unique<ChoiceStep> (proc, param, label); auto* r = c.get(); add (s, std::move (c), col, row, 40); return r; }
        void onOff (int s, int param, const char* label, int col, int row) { add (s, std::make_unique<SwitchStep> (proc, param, label), col, row, 40); }
        sk::ui::Row* slide (int s, int param, const char* label, int col, int row)
        {
            auto c = std::make_unique<sk::ui::Row> (proc, param, label); c->setStacked (true);
            auto* r = c.get(); add (s, std::move (c), col, row, 34); return r;
        }
        void make (int s)
        {
            auto& p = panes[(size_t) s];
            if (s < srcLfo) add (s, std::make_unique<BigDial> (proc, s), -1, 0, 170);
            else if (s < srcSteps)
            {
                const int k = s - srcLfo;
                pick (s, lfoP (k, lShape), "Shape", 0, 0); p.locked = pick (s, lfoP (k, lDiv), "Length", 1, 0); pick (s, lfoP (k, lPolar), "Range", 2, 0);
                onOff (s, lfoP (k, lSync), "Follow the host", 0, 1); p.free = slide (s, lfoP (k, lRate), "Speed", 1, 1); slide (s, lfoP (k, lPhase), "Start", 2, 1);
                p.syncParam = lfoP (k, lSync);
            }
            else if (s < srcFollower)
            {
                const int k = s - srcSteps;
                add (s, std::make_unique<StepBars> (proc, k), -1, 0, 72);
                slide (s, stepP (k, sLen), "Steps", 0, 0); p.locked = pick (s, stepP (k, sDiv), "One step is", 1, 0); slide (s, stepP (k, sGlide), "Glide", 2, 0);
                onOff (s, stepP (k, sSync), "Follow the host", 0, 1); p.free = slide (s, stepP (k, sRate), "Speed", 1, 1);
                p.syncParam = stepP (k, sSync);
            }
            else if (s == srcFollower)
            {
                slide (s, pFolGain, "Gain", 0, 0); slide (s, pFolAtk, "Rise", 1, 0); slide (s, pFolRel, "Fall", 2, 0);
                p.note = "It follows the loudness of the track that Puppeteer sits on. Raise Gain if the line stays low."; p.noteY = 168;
            }
            else if (s == srcTransient)
            {
                slide (s, pHitSens, "Sensitivity", 0, 0); slide (s, pHitAtk, "Rise", 1, 0); slide (s, pHitDecay, "Fall", 2, 0);
                p.note = "It jumps at each hit on the track that Puppeteer sits on. Raise Sensitivity if it misses some."; p.noteY = 168;
            }
            else if (s < srcChaos)
            {
                const int k = s - srcRandom;
                pick (s, rndP (k, rMode), "Kind", 0, 0); p.locked = pick (s, rndP (k, rDiv), "New value every", 1, 0); slide (s, rndP (k, rSmooth), "Smooth", 2, 0);
                onOff (s, rndP (k, rSync), "Follow the host", 0, 1); p.free = slide (s, rndP (k, rRate), "Speed", 1, 1);
                p.syncParam = rndP (k, rSync);
            }
            else if (s == srcChaos)
            {
                pick (s, pChType, "Kind", 0, 0); slide (s, pChSpeed, "Speed", 1, 0); slide (s, pChSmooth, "Smooth", 2, 0); slide (s, pChChar, "Character", 0, 1);
            }
            else if (s < srcListen)
            {
                const int k = s - srcMath;
                pick (s, mathP (k, xA), "A", 0, 0); pick (s, mathP (k, xOp), "Do", 1, 0); pick (s, mathP (k, xB), "B", 2, 0); slide (s, mathP (k, xAmt), "Amount", 0, 1);
            }
            else
            {
                const int k = s - srcListen;
                auto b = std::make_unique<BigKey> (14.0f);
                b->onClick = [k] { if (shared != nullptr && shared->openPicker) shared->openPicker (srcListen + k, 0, k); };
                b->setTooltip ("Choose what it hears: the level of any linked plugin, and for some a signal of their own (Aether's pitch, Slumber's echo).");
                earKeys[(size_t) k] = b.get();
                add (s, std::move (b), 0, 0, 34, 3);
                p.note = "It follows a signal of another Audio Summoner plugin: one plugin's sound moves another one's knobs."; p.noteY = 160;
            }
        }
        void timerCallback() override
        {
            auto& p = panes[(size_t) cur];
            if (p.syncParam >= 0)
            {
                const bool on = proc.getParam (p.syncParam) > 0.5f;
                p.free->setDimmed (on, "synced");
                p.locked->setDimmed (! on, "free");
            }
            if (cur >= srcListen)
            {
                const auto& e = proc.ear (cur - srcListen);
                auto* l = proc.findLinked (e.target);
                earKeys[(size_t) (cur - srcListen)]->set (e.target == 0 ? juce::String ("Choose what it hears") : (l != nullptr ? l->title() : juce::String ("Not loaded now")) + ": " + e.signal, e.target == 0, false);
            }
        }
        PuppeteerProcessor& proc;
        Scope scope;
        std::vector<Pane> panes;
        std::array<BigKey*, 4> earKeys {};
        int cur = 0;
    };

    // ---- 2 and 3: what it moves, and how far
    class ConnectionsPanel : public juce::Component, public juce::SettableTooltipClient, private juce::ScrollBar::Listener
    {
    public:
        explicit ConnectionsPanel (PuppeteerProcessor& p) : proc (p), connect (17.0f), list (14.0f), keep (12.5f), clear (12.5f), bar (true)
        {
            connect.setTooltip ("Press it, then move any knob, slider or switch in any other Audio Summoner plugin. It is connected at once. Press again to stop waiting.");
            list.setTooltip ("Every plugin Puppeteer can reach, with all its knobs, to pick from by name.");
            sk::help::setTipTitle (connect, "Connect a knob"); sk::help::setTipTitle (list, "Pick from a list");
            connect.onClick = [this] { if (proc.isLearning()) proc.cancelLearn(); else proc.startLearn (sel()); said.clear(); repaint(); };
            list.onClick = [this] { if (shared != nullptr && shared->openPicker) shared->openPicker (sel(), 0, -1); };
            keep.onClick = [this] { proc.keepCopy(); }; clear.onClick = [this] { proc.clearCopy(); };
            keep.set ("Keep them", true, false); clear.set ("Start empty", false, false); list.set ("Pick from a list", false, false); connect.set ("Connect a knob", true, false);
            bar.setAutoHide (false); bar.addListener (this); bar.setColour (juce::ScrollBar::thumbColourId, juce::Colours::transparentBlack);
            for (juce::Component* c : { (juce::Component*) &connect, (juce::Component*) &list }) addAndMakeVisible (*c);
            for (juce::Component* c : { (juce::Component*) &keep, (juce::Component*) &clear, (juce::Component*) &bar }) addChildComponent (*c);
        }
        void setAll (bool a) { all = a; first = 0; repaint(); }
        bool showsAll() const { return all; }

        void resized() override { connect.setBounds (14, 33, 214, 35); list.setBounds (236, 33, 104, 35); }

        // ten times a second: what changed; thirty: the dots that ride the amounts
        void tick (int count)
        {
            if (auto n = proc.takeNote(); n.isNotEmpty()) { said = n; saidTill = nowSec() + 7.0; repaint(); }
            if (said.isNotEmpty() && nowSec() > saidTill) { said.clear(); repaint(); }
            connect.set (proc.isLearning() ? "Now move any knob  (click to stop)" : "Connect a knob", true, proc.isLearning());
            const bool held = proc.isHeld();
            if (held != keep.isVisible()) { keep.setVisible (held); clear.setVisible (held); connect.setEnabled (! held); }
            const juce::String now = state();
            if (now != last) { last = now; repaint(); }
            if (count % 2 == 0)
            {
                const auto v = rows();
                for (int i = 0; i < visible() && first + i < (int) v.size(); ++i) repaint (track (rowRect (i)).expanded (4.0f, 8.0f).getSmallestIntegerContainer());
            }
        }

        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            sk::gm::hand::card (g, b.reduced (1.0f), 10.0f, outerFill(), false);
            if (proc.isLearning()) { g.setColour (red()); g.strokePath (sk::gm::cut (b.reduced (1.5f), 10.0f), juce::PathStrokeType (1.6f)); }
            panelHead (g, b, "2   Pick what it moves,   3   set how far");

            // which list: this source's, or everything
            int mine = 0; for (auto& t : proc.threads()) mine += t.src == sel();
            const int total = (int) proc.threads().size();
            const auto f = skc::sans (11.5f, true);
            const juce::String names[2] = { srcName (sel()) + "  " + juce::String (mine), "All  " + juce::String (total) };
            const float wa = juce::jmin (54.0f, widthOf (f, names[1]) + 16.0f), wo = juce::jmin (78.0f, widthOf (f, names[0]) + 16.0f);
            tabs[1] = { b.getRight() - 14.0f - wa, 39.0f, wa, 24.0f }; tabs[0] = { tabs[1].getX() - 4.0f - wo, 39.0f, wo, 24.0f };
            for (int i = 0; i < 2; ++i)
            {
                const bool on = (i == 1) == all;
                cutBox (g, tabs[i], 4.5f, on ? outerFill().interpolatedWith (gold(), 0.22f) : outerFill(), on ? gold() : hoverTab == i ? skc::dim : edgeCol(), on ? 1.3f : 1.0f);
                // the count stands apart from a name that ends in a number
                juce::AttributedString t; t.setJustification (juce::Justification::centred); t.setWordWrap (juce::AttributedString::none);
                const float fit = juce::jmin (1.0f, (tabs[i].getWidth() - 8.0f) / widthOf (f, names[i]));
                t.append (i == 0 ? srcName (sel()) : juce::String ("All"), f.withHorizontalScale (fit), on ? skc::text : skc::dim);
                t.append ("  " + juce::String (i == 0 ? mine : total), f.withHorizontalScale (fit), gold());
                t.draw (g, tabs[i]);
            }

            float y = listTop();
            banner (g);
            const auto v = rows();
            first = juce::jlimit (0, juce::jmax (0, (int) v.size() - visible()), first);
            const bool more = (int) v.size() > visible();
            bar.setVisible (more);
            if (more)
            {
                bar.setBounds ((int) b.getRight() - 14, (int) y, 10, (int) (listBottom() - y));
                bar.setRangeLimits (0.0, (double) v.size(), juce::dontSendNotification); bar.setCurrentRange ((double) first, (double) visible(), juce::dontSendNotification);
                const auto r = bar.getBounds().toFloat();
                g.setColour (trackCol()); g.fillRoundedRectangle (r.getCentreX() - 1.0f, r.getY(), 2.0f, r.getHeight(), 1.0f);
                g.setColour (gold()); g.fillRoundedRectangle (r.getCentreX() - 2.0f, r.getY() + r.getHeight() * (float) first / (float) v.size(), 4.0f, r.getHeight() * (float) visible() / (float) v.size(), 2.0f);
            }
            if (v.empty()) steps (g);
            else for (int i = 0; i < visible() && first + i < (int) v.size(); ++i) row (g, rowRect (i), v[(size_t) (first + i)], first + i);
            reach (g);
        }

        void mouseMove (const juce::MouseEvent& e) override
        {
            int t = -1; for (int i = 0; i < 2; ++i) if (tabs[i].contains (e.position)) t = i;
            int c = -1; for (int i = 0; i < (int) chips.size(); ++i) if (chips[(size_t) i].r.contains (e.position)) c = i;
            const int r = rowAt (e.position); const Part p = r >= 0 ? partAt (e.position, r) : Part::none;
            if (t != hoverTab || c != hoverChip || r != hoverRow || p != hoverPart) { hoverTab = t; hoverChip = c; hoverRow = r; hoverPart = p; repaint(); }
            juce::String tip;
            if (t == 0) tip = "Only what " + srcName (sel()) + " moves.";
            else if (t == 1) tip = "Everything this Puppeteer moves.";
            else if (c >= 0) tip = "Click to pick one of its knobs for " + srcName (sel()) + ".";
            else if (p == Part::amount) tip = "How far it moves: drag. To the right it goes up, to the left it goes down. Double-click for 25 %, right-click for more.";
            else if (p == Part::percent) tip = "Click to type how far it moves.";
            else if (p == Part::offset) tip = "A head start for this knob only, so two knobs on one source do not move together: 180 is the opposite. Drag it, click to type, double-click for 0.";
            else if (p == Part::close) tip = "Remove this connection.";
            else if (p == Part::name) tip = proc.threadLive (threadAt (r)) ? juce::String ("Right-click for more.") : juce::String ("Click to move it to another plugin.");
            setTooltip (tip);
            setMouseCursor (p == Part::amount || p == Part::offset ? juce::MouseCursor::LeftRightResizeCursor : p == Part::percent ? juce::MouseCursor::IBeamCursor
                            : t >= 0 || c >= 0 || p == Part::close || (p == Part::name && ! proc.threadLive (threadAt (r))) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        }
        void mouseExit (const juce::MouseEvent&) override { hoverTab = hoverChip = hoverRow = -1; hoverPart = Part::none; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            drag = -1;
            for (int i = 0; i < 2; ++i) if (tabs[i].contains (e.position)) { setAll (i == 1); return; }
            for (auto& c : chips) if (c.r.contains (e.position)) { if (shared != nullptr && shared->openPicker) shared->openPicker (sel(), c.id, -1); return; }
            const int r = rowAt (e.position);
            if (r < 0) return;
            const int ti = rows()[(size_t) r];
            const auto p = partAt (e.position, r);
            if (p == Part::close) { proc.removeThread (ti); repaint(); return; }
            if (e.mods.isPopupMenu() || (p == Part::name && ! proc.threadLive (proc.threads()[(size_t) ti]))) { if (shared != nullptr && shared->openThreadMenu) shared->openThreadMenu (ti, this, e.position); return; }
            if (p == Part::amount || p == Part::offset || p == Part::percent) { drag = ti; part = p; moved = false; startV = p == Part::offset ? proc.threads()[(size_t) ti].phase : proc.threads()[(size_t) ti].amount; }
            if (p == Part::amount) set (e);
        }
        void mouseDrag (const juce::MouseEvent& e) override { if (drag >= 0) { moved = moved || e.getDistanceFromDragStart() > 2; if (moved) set (e); } }
        void mouseUp (const juce::MouseEvent& e) override
        {
            const int d = drag; drag = -1;
            if (d >= 0 && ! moved && e.getNumberOfClicks() < 2 && (part == Part::percent || part == Part::offset)) type (d, part, rowAt (e.position));
        }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            const int r = rowAt (e.position);
            if (r < 0) return;
            const int ti = rows()[(size_t) r];
            if (partAt (e.position, r) == Part::amount) proc.setAmount (ti, 0.25f);
            if (partAt (e.position, r) == Part::offset) { editor.reset(); proc.setPhase (ti, 0.0f); }
            repaint();
        }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (w.deltaY != 0.0f) { first += w.deltaY < 0 ? 1 : -1; editor.reset(); repaint(); } }

    private:
        enum class Part { none, name, amount, percent, offset, close };
        static constexpr float kRowH = 43.0f, kStep = 47.6f;
        int sel() const { return shared != nullptr ? shared->sel : 0; }
        std::vector<int> rows() const
        {
            std::vector<int> v; const auto& T = proc.threads();
            if (! all) { for (int i = 0; i < (int) T.size(); ++i) if (T[(size_t) i].src == sel()) v.push_back (i); }
            else for (int s = 0; s < kNumSources; ++s) for (int i = 0; i < (int) T.size(); ++i) if (T[(size_t) i].src == s) v.push_back (i);   // together by what moves them
            return v;
        }
        const PuppeteerProcessor::Thread& threadAt (int r) const { static const PuppeteerProcessor::Thread none; const auto v = rows(); return juce::isPositiveAndBelow (r, (int) v.size()) ? proc.threads()[(size_t) v[(size_t) r]] : none; }

        // one line across the list when something needs saying
        juce::String warning() const
        {
            if (! proc.linkWorks()) return "The link could not open its shared file, so no plugin can be reached.";
            if (proc.slot() < 0) return "Four Puppeteers are running already. Remove one of them to use this one.";
            if (proc.isHeld()) return "This is a copy of another Puppeteer, so it holds still for now. Should it move the same knobs too?";
            return said;
        }
        float listTop() const { return warning().isNotEmpty() ? 81.0f + (proc.isHeld() ? 62.0f : 36.0f) : 81.0f; }
        float listBottom() const { return (float) getHeight() - 52.0f; }
        int visible() const { return juce::jmax (1, (int) ((listBottom() - listTop() + kStep - kRowH) / kStep)); }
        juce::Rectangle<float> rowRect (int i) const { return { 14.0f, listTop() + (float) i * kStep, (float) getWidth() - 28.0f - ((int) rows().size() > visible() ? 6.0f : 0.0f), kRowH }; }
        static juce::Rectangle<float> track (juce::Rectangle<float> r) { return { r.getRight() - 244.0f, r.getCentreY() - 1.0f, 136.0f, 3.0f }; }
        static juce::Rectangle<float> percentR (juce::Rectangle<float> r) { return { r.getRight() - 102.0f, r.getY() + 8.0f, 42.0f, r.getHeight() - 16.0f }; }
        static juce::Rectangle<float> offsetR (juce::Rectangle<float> r) { return { r.getRight() - 58.0f, r.getY() + 4.0f, 33.0f, r.getHeight() - 8.0f }; }
        static juce::Rectangle<float> closeR (juce::Rectangle<float> r) { return { r.getRight() - 23.0f, r.getCentreY() - 10.0f, 20.0f, 20.0f }; }
        int rowAt (juce::Point<float> p) const { const int n = (int) rows().size(); for (int i = 0; i < visible() && first + i < n; ++i) if (rowRect (i).contains (p)) return first + i; return -1; }
        Part partAt (juce::Point<float> p, int r) const
        {
            const auto b = rowRect (r - first);
            if (closeR (b).contains (p)) return Part::close;
            if (isPeriodic (threadAt (r).src) && offsetR (b).contains (p)) return Part::offset;
            if (percentR (b).contains (p)) return Part::percent;
            return track (b).expanded (7.0f, 16.0f).contains (p) ? Part::amount : Part::name;
        }

        juce::String state() const
        {
            juce::String s; s << sel() << (all ? "a" : "o") << (int) proc.linked().size() << warning() << (proc.isLearning() ? "L" : "") << (sel() < srcLfo && proc.getParam (pMacro1 + sel()) < 0.05f ? "0" : "");
            for (auto& t : proc.threads()) s << t.src << t.param << t.amount << t.phase << (int) proc.threadLive (t) << (t.src < srcLfo && proc.getParam (pMacro1 + t.src) < 0.05f ? "0" : "");
            for (auto& l : proc.linked()) s << l.title() << (int) l.colour.getARGB();
            for (int k = 0; k < 4; ++k) s << (int) (proc.ear (k).target != 0);
            return s;
        }

        void banner (juce::Graphics& g)
        {
            const auto w = warning();
            if (w.isEmpty()) return;
            const juce::Rectangle<float> r (14.0f, 76.0f, (float) getWidth() - 28.0f, proc.isHeld() ? 60.0f : 32.0f);
            cutBox (g, r, 6.0f, outerFill().interpolatedWith (red(), 0.12f), red(), 1.2f);
            words (g, w, r.withHeight (proc.isHeld() ? 28.0f : 32.0f).reduced (10.0f, 0.0f), skc::sans (11.0f, true), skc::text, juce::Justification::centredLeft, 0.75f);
            if (proc.isHeld()) { keep.setBounds ((int) r.getX() + 10, (int) r.getY() + 28, 110, 26); clear.setBounds ((int) r.getX() + 128, (int) r.getY() + 28, 110, 26); }
        }

        void row (juce::Graphics& g, juce::Rectangle<float> r, int ti, int index)
        {
            const auto& t = proc.threads()[(size_t) ti];
            const bool live = proc.threadLive (t), hov = index == hoverRow, held = proc.isHeld();
            cutBox (g, r, 5.5f, hov ? boxFill().brighter (dayLook() ? 0.02f : 0.05f) : boxFill(), hov ? skc::dim.withAlpha (0.6f) : edgeCol());
            const auto col = proc.threadColour (t);
            g.setColour (col.getAlpha() > 0 ? col : skc::dim); g.fillRect (r.getX() + 5.0f, r.getY() + 7.0f, 3.0f, r.getHeight() - 14.0f);
            float x = r.getX() + 15.0f;
            if (all) { words (g, srcName (t.src), { x, r.getY(), 56.0f, r.getHeight() }, skc::sans (11.5f, true), gold(), juce::Justification::centredLeft, 0.75f); x += 60.0f; }

            // the knob, and under it where it is, or why it does not move
            const auto kept = proc.threadKept (t);
            juce::String under = proc.threadPlace (t); bool bad = ! live;
            if (live && kept == PuppeteerProcessor::Kept::delay) { under << ": it changes the delay, better removed"; bad = true; }
            else if (live && kept == PuppeteerProcessor::Kept::still) { under << ": it only moves by hand"; bad = true; }
            else if (live && t.src < srcLfo && proc.getParam (pMacro1 + t.src) < 0.05f) { under << ". Turn " << srcName (t.src) << " to move it"; }
            else if (live && t.src >= srcListen && proc.ear (t.src - srcListen).target == 0) { under << ". Choose what " << srcName (t.src) << " hears"; }
            const float w = track (r).getX() - 12.0f - x;
            words (g, proc.threadTitle (t), { x, r.getY() + 5.0f, w, 18.0f }, head (14.5f), live ? skc::text : skc::dim, juce::Justification::centredLeft, 0.75f);
            words (g, under, { x, r.getY() + 23.0f, w, 15.0f }, small (12.0f), bad ? red() : skc::dim, juce::Justification::centredLeft, 0.72f);

            // how far, from the middle; the dot is what it does now
            const auto tr = track (r);
            const float mid = tr.getCentreX(), at = mid + t.amount * tr.getWidth() * 0.5f, cy = tr.getCentreY();
            g.setColour (trackCol()); g.fillRoundedRectangle (tr, 1.5f);
            g.setColour (gold().withAlpha (live && ! held ? 1.0f : 0.5f)); g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (mid, at), tr.getY(), juce::jmax (mid, at), tr.getBottom()));
            g.setColour (skc::dim); g.fillRect (mid - 0.5f, cy - 6.0f, 1.0f, 12.0f);
            sk::gm::diamond (g, { at, cy }, 5.6f, skc::text); sk::gm::diamond (g, { at, cy }, 2.6f, gold());
            if (live && ! held) dot (g, { mid + juce::jlimit (-1.0f, 1.0f, t.amount * valueNow (t)) * tr.getWidth() * 0.5f, cy }, 2.7f, dayLook() ? red() : hot());
            const int pc = (int) std::lround (t.amount * 100.0f);
            words (g, (pc > 0 ? "+" : pc < 0 ? juce::String::fromUTF8 ("\xe2\x88\x92") : juce::String()) + juce::String (std::abs (pc)) + " %", percentR (r), skc::sans (12.5f, true), skc::text, juce::Justification::centredRight);
            if (isPeriodic (t.src))
            {
                const auto o = offsetR (r);
                const bool ho = hov && hoverPart == Part::offset;
                words (g, "offset", o.withHeight (o.getHeight() * 0.48f), small (10.5f), ho ? gold() : skc::dim, juce::Justification::centredRight);
                words (g, juce::String ((int) std::lround (t.phase * 360.0f) % 360) + juce::String::fromUTF8 ("\xc2\xb0"), o.withTrimmedTop (o.getHeight() * 0.42f), skc::sans (10.5f, true), ho ? gold() : skc::text, juce::Justification::centredRight);
            }
            cross (g, closeR (r).getCentre(), 3.4f, hov && hoverPart == Part::close ? red() : skc::dim);
        }

        // nothing here yet: the three steps, the first one done
        void steps (juce::Graphics& g)
        {
            const int s = sel();
            const bool none = proc.linked().empty();
            juce::String a, b;
            const auto n = srcName (s);
            if (s < srcLfo) { const int v = (int) std::lround (proc.getParam (pMacro1 + s)); a = n + " is picked."; b = v == 0 ? "It stands at 0 %, so turn it up when you want to hear it." : "It stands at " + juce::String (v) + " %. Turn it or automate it."; }
            else if (s == srcFollower || s == srcTransient) { a = n + (s == srcTransient ? " is picked: it listens to this track." : " is picked: it listens to this track."); b = "Put Puppeteer on the track that should do the moving."; }
            else if (s >= srcListen && proc.ear (s - srcListen).target == 0) { a = n + " is picked, but hears nothing yet."; b = "Choose what it hears on the left first."; }
            else { a = n + " is picked and running."; b = "Pick another on the left if you want a different movement."; }
            const juce::String text[3][2] = { { a, b }, { "Press Connect a knob.", "Puppeteer waits for you." },
                                              { none ? "Put an Audio Summoner plugin on any track." : "Move any knob in another Audio Summoner plugin.", none ? "Then move one of its knobs: it starts to move at once." : "It starts to move at once. Then set how far here." } };
            float y = listTop() + 28.0f;
            const int now = proc.isLearning() ? 2 : 0;
            for (int i = 0; i < 3; ++i)
            {
                const juce::Rectangle<float> k (36.0f, y, 33.0f, 33.0f);
                cutBox (g, k, 8.0f, i == now ? (now == 2 ? red() : gold()) : boxFill(), i == now && now == 2 ? red() : gold(), 1.2f);
                words (g, juce::String (i + 1), k, head (17.0f), i == now ? (now == 2 ? juce::Colour (0xfffff4ec) : sk::gm::hand::keyInk (true)) : skc::text, juce::Justification::centred);
                words (g, text[i][0], { 82.0f, y - 2.0f, (float) getWidth() - 100.0f, 20.0f }, head (16.0f), skc::text);
                words (g, text[i][1], { 82.0f, y + 17.0f, (float) getWidth() - 100.0f, 17.0f }, small (13.5f), skc::dim);
                y += 62.0f;
            }
        }

        // along the foot: the plugins in reach
        void reach (juce::Graphics& g)
        {
            const auto& L = proc.linked();
            const float y = (float) getHeight() - 32.0f;
            chips.clear();
            words (g, L.empty() ? "No other Audio Summoner plugin in this project yet. Any of them on any track shows up here." : "Plugins it can reach in this project, click one to see its knobs",
                   { 14.0f, y - 18.0f, (float) getWidth() - 28.0f, 15.0f }, small (12.5f), skc::dim);
            const auto f = skc::sans (11.0f, true);
            float x = 14.0f; const float end = (float) getWidth() - 14.0f;
            for (int i = 0; i < (int) L.size(); ++i)
            {
                const auto name = L[(size_t) i].title();
                const float w = juce::jmin (150.0f, widthOf (f, name) + 25.0f);
                const int left = (int) L.size() - i;
                if (x + w > end - (left > 1 ? 58.0f : 0.0f))
                {
                    const juce::Rectangle<float> r (x, y, juce::jmin (54.0f, end - x), 23.0f);
                    cutBox (g, r, 4.5f, boxFill(), hoverChip == i ? gold() : edgeCol());
                    words (g, "+" + juce::String (left) + " more", r, skc::sans (10.5f, true), skc::text, juce::Justification::centred, 0.7f);
                    chips.push_back ({ r, 0 });
                    break;
                }
                const juce::Rectangle<float> r (x, y, w, 23.0f);
                cutBox (g, r, 4.5f, boxFill(), hoverChip == i ? gold() : edgeCol());
                g.setColour (L[(size_t) i].colour.getAlpha() > 0 ? L[(size_t) i].colour : skc::dim); g.fillRect (r.getX() + 6.0f, r.getY() + 5.5f, 3.0f, 12.0f);
                words (g, name, r.withTrimmedLeft (14.0f).withTrimmedRight (6.0f), f, skc::text, juce::Justification::centredLeft, 0.7f);
                chips.push_back ({ r, L[(size_t) i].id });
                x += w + 6.0f;
            }
        }

        void set (const juce::MouseEvent& e)
        {
            const int r = rowOf (drag);
            if (! juce::isPositiveAndBelow (drag, (int) proc.threads().size()) || r < 0) return;
            if (part == Part::offset) proc.setPhase (drag, startV + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / (e.mods.isShiftDown() ? 1440.0f : 240.0f));
            else
            {
                const auto tr = track (rowRect (r - first));
                float v = part == Part::percent || e.mods.isShiftDown() ? startV + (float) (e.getDistanceFromDragStartX() - (part == Part::percent ? e.getDistanceFromDragStartY() : 0)) / (e.mods.isShiftDown() ? 500.0f : 150.0f)
                                                                         : (e.position.x - tr.getCentreX()) / (tr.getWidth() * 0.5f);
                if (std::abs (v) < 0.02f) v = 0.0f;
                proc.setAmount (drag, v);
            }
            repaint();
        }
        // what a connection gets now: an LFO or steps with an offset of its own are elsewhere in the round
        static float valueNow (const PuppeteerProcessor::Thread& t)
        {
            if (shared == nullptr || ! shared->have || ! isPeriodic (t.src) || t.phase == 0.0f) return valueOf (t.src);
            return sk::link::evalPeriodic (shared->v.defs[t.src - srcLfo], shared->v.cyc[t.src - srcLfo] + (double) t.phase);
        }
        int rowOf (int ti) const { const auto v = rows(); for (int i = 0; i < (int) v.size(); ++i) if (v[(size_t) i] == ti) return i; return -1; }
        void type (int ti, Part p, int r)
        {
            if (r < 0) return;
            const auto& t = proc.threads()[(size_t) ti];
            editor = std::make_unique<juce::TextEditor>();
            auto& ed = *editor;
            ed.setFont (skc::sans (12.0f, true)); ed.setJustification (juce::Justification::centred);
            ed.setColour (juce::TextEditor::backgroundColourId, outerFill()); ed.setColour (juce::TextEditor::textColourId, skc::text);
            ed.setColour (juce::TextEditor::outlineColourId, gold()); ed.setColour (juce::TextEditor::focusedOutlineColourId, gold()); ed.setColour (juce::CaretComponent::caretColourId, gold());
            ed.setColour (juce::TextEditor::highlightColourId, gold().withAlpha (0.35f)); ed.setColour (juce::TextEditor::highlightedTextColourId, skc::text);
            ed.setInputRestrictions (5, "-+0123456789."); ed.setText (juce::String (p == Part::offset ? (int) std::lround (t.phase * 360.0f) : (int) std::lround (t.amount * 100.0f)), false);
            const auto b = rowRect (r - first);
            ed.setBounds ((p == Part::offset ? offsetR (b).expanded (4.0f, -6.0f) : percentR (b).expanded (2.0f, -1.0f)).getSmallestIntegerContainer());
            addAndMakeVisible (ed); ed.grabKeyboardFocus(); ed.selectAll();
            juce::Component::SafePointer<ConnectionsPanel> safe (this);
            const auto close = [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { if (safe->editor != nullptr) safe->editor->onFocusLost = nullptr; safe->editor.reset(); safe->repaint(); } }); };
            const auto take = [this, ti, p, close]
            {
                if (editor != nullptr && editor->getText().isNotEmpty() && juce::isPositiveAndBelow (ti, (int) proc.threads().size()))
                { const float v = editor->getText().getFloatValue(); if (p == Part::offset) proc.setPhase (ti, v / 360.0f); else proc.setAmount (ti, v / 100.0f); }
                close();
            };
            ed.onReturnKey = take; ed.onFocusLost = take; ed.onEscapeKey = [this, close] { if (editor != nullptr) editor->onFocusLost = nullptr; close(); };
        }
        void scrollBarMoved (juce::ScrollBar*, double start) override { const int f = (int) std::lround (start); if (f != first) { first = f; editor.reset(); repaint(); } }

        PuppeteerProcessor& proc;
        BigKey connect, list, keep, clear;
        juce::ScrollBar bar;
        struct Chip { juce::Rectangle<float> r; uint64_t id; };
        std::vector<Chip> chips;
        juce::Rectangle<float> tabs[2];
        std::unique_ptr<juce::TextEditor> editor;
        juce::String last, said;
        double saidTill = 0.0;
        bool all = false, moved = false;
        int first = 0, hoverTab = -1, hoverChip = -1, hoverRow = -1, drag = -1;
        Part hoverPart = Part::none, part = Part::none;
        float startV = 0.0f;
    };

    //==========================================================================
    // The list of knobs: a page laid over the window. The linked plugins down the left (track colour, plugin, track),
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
            search.setTextToShowWhenEmpty (ear >= 0 ? "Search signals" : "Search knobs", skc::dim);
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
            sk::sigilui::draw (g, kSourceNames[src], sig, hot().withAlpha (a), 1.3f);
            candle (g, sig.getX() - 12.0f, sig.getBottom() - 4.0f, 10.0f, 0.8f, 1.0f);
            candle (g, sig.getRight() + 12.0f, sig.getBottom() - 4.0f, 10.0f, 0.8f, 2.0f);
            g.setColour (gold().withAlpha (a));
            g.setFont ((grimoire::on() ? grimoire::display (19.0f) : skc::title (15.0f)).withExtraKerningFactor (0.08f));
            const juce::String what = ear >= 0 ? "LISTEN " + juce::String (ear + 1) : "CONNECT " + srcName (src).toUpperCase();
            g.drawText (what, juce::Rectangle<float> (P.getX() + 92.0f, P.getY() + 12.0f, 360.0f, 22.0f), juce::Justification::centredLeft, false);
            g.setColour (skc::dim.withAlpha (a));
            g.setFont (grimoire::on() ? grimoire::italic (13.0f) : skc::sans (11.0f));
            g.drawText (ear >= 0 ? "choose a signal a linked plugin gives" : "pick what it moves", juce::Rectangle<float> (P.getX() + 92.0f, P.getY() + 32.0f, 360.0f, 16.0f), juce::Justification::centredLeft, false);
            closeRect = juce::Rectangle<float> (P.getRight() - 34.0f, P.getY() + 12.0f, 20.0f, 20.0f);
            g.setColour ((hoverClose ? skc::text : skc::dim).withAlpha (a));
            g.drawLine (closeRect.getX() + 5, closeRect.getY() + 5, closeRect.getRight() - 5, closeRect.getBottom() - 5, 1.4f);
            g.drawLine (closeRect.getRight() - 5, closeRect.getY() + 5, closeRect.getX() + 5, closeRect.getBottom() - 5, 1.4f);

            // the linked plugins
            const auto& L = proc.linked();
            g.setColour (gold().withAlpha (0.8f * a));
            g.setFont ((grimoire::on() ? grimoire::display (12.5f) : skc::title (10.0f)).withExtraKerningFactor (0.14f));
            g.drawText ("PLUGINS", juce::Rectangle<float> (P.getX() + 20.0f, P.getY() + 62.0f, 160.0f, 16.0f), juce::Justification::centredLeft, false);
            if (L.empty())
            {
                g.setColour (skc::dim.withAlpha (a));
                g.setFont (skc::sans (11.5f));
                g.drawFittedText ("No other Audio Summoner plugin yet. Put one on any track and it shows up here.", juce::Rectangle<float> (P.getX() + 20.0f, P.getY() + 84.0f, 160.0f, 60.0f).toNearestInt(), juce::Justification::topLeft, 4, 0.9f);
            }
            if (proc.findLinked (chosen) == nullptr && ! L.empty()) chosen = L.front().id;   // the one shown was taken out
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
                g.drawFittedText (L[(size_t) i].plugin, r.withTrimmedLeft (13.0f).withHeight (17.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
                g.setColour (skc::dim.withAlpha (a));
                g.setFont (skc::sans (10.0f));
                const auto tr = L[(size_t) i].track.isNotEmpty() ? L[(size_t) i].track : juce::String ("slot ") + juce::String (L[(size_t) i].slot + 1);
                g.drawFittedText (tr, r.withTrimmedLeft (13.0f).withTrimmedTop (14.0f).withTrimmedBottom (1.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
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
            g.drawText (note.isNotEmpty() ? note : juce::String::fromUTF8 (ear >= 0 ? "Click to listen  \xc2\xb7  Esc to close" : "Click to connect or to undo it  \xc2\xb7  Shift-click for several  \xc2\xb7  Esc to close"),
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
                if (i < (int) l->kept.size() && l->kept[(size_t) i])   // offered no more, shown only where it is connected already
                {
                    bool here = false;
                    for (auto& th : proc.threads()) here = here || (th.target == l->id && th.param == pr.first && th.src == src);
                    if (! here) continue;
                }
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
            const auto mc = (t.bound || hov ? hot() : gold().withAlpha (0.7f)).withMultipliedAlpha (a);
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
            const juce::String sub = t.bound ? (ear >= 0 ? juce::String ("listening") : "moves  " + juce::String ((int) std::lround (t.amount * 100.0f)) + " %") : t.info;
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
                if (! proc.threadLive (t))
                {
                    // its plugin is gone: the connections can go to another one that has the same knob
                    homes = proc.homesFor (t);
                    for (int i = 0; i < juce::jmin (5, (int) homes.size()); ++i)
                        if (auto* l = proc.findLinked (homes[(size_t) i])) items.push_back ({ 10 + i, "Move to " + l->title(), {}, 6 });
                }
                items.push_back ({ 1, "All the way up", "100 %", 0 });
                items.push_back ({ 2, "All the way down", "-100 %", 1 });
                items.push_back ({ 3, "The other way", "turn it round", 2 });
                items.push_back ({ 4, "Back to a quarter", "25 %", 3 });
                if (isPeriodic (t.src)) items.push_back ({ 5, "No offset", juce::String ((int) std::lround (t.phase * 360.0f)) + juce::String::fromUTF8 ("\xc2\xb0 now"), 4 });
                items.push_back ({ 6, "Remove", "the connection", 5 });
            }
            setWantsKeyboardFocus (true);
            startTimerHz (30);
        }

        void resized() override
        {
            const float w = 226.0f, h = 52.0f + (float) items.size() * kRowH + 10.0f;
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
            sk::sigilui::draw (g, kSourceNames[src], sg, hot().withAlpha (a), 1.1f);
            g.setColour (skc::text.withAlpha (a));
            g.setFont (skc::sans (12.5f, true));
            g.drawFittedText (title, juce::Rectangle<float> (B.getX() + 46.0f, B.getY() + 10.0f, B.getWidth() - 56.0f, 16.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
            g.setColour (skc::dim.withAlpha (a));
            g.setFont (skc::sans (10.0f));
            g.drawFittedText (srcName (src) + juce::String::fromUTF8 ("  \xe2\x86\x92  ") + place,
                              juce::Rectangle<float> (B.getX() + 46.0f, B.getY() + 26.0f, B.getWidth() - 56.0f, 13.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
            g.setColour (gold().withAlpha (0.3f * a));
            g.drawHorizontalLine ((int) (B.getY() + 46.0f), B.getX() + 12.0f, B.getRight() - 12.0f);

            // the deeds
            for (int i = 0; i < (int) items.size(); ++i)
            {
                const auto r = rowRect (i).translated (0.0f, (1.0f - a) * 6.0f);
                const auto& it = items[(size_t) i];
                const bool hov = i == hover, cut = it.id == 6;
                const auto ink = cut ? crimson().brighter (0.35f) : hot();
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
                g.drawFittedText (it.label, juce::Rectangle<float> (r.getX() + 28.0f, r.getY(), r.getWidth() - (it.note.isEmpty() ? 34.0f : 106.0f), r.getHeight()).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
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
                const float d = mark == 0 ? 1.0f : -1.0f;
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
            else if (mark == 6)
            {
                // an arrow into a box
                g.drawLine (m.getX(), ct.y, m.getRight() - 5.0f, ct.y, 1.3f);
                juce::Path a; a.addTriangle (m.getRight() - 3.0f, ct.y, m.getRight() - 7.0f, ct.y - 3.0f, m.getRight() - 7.0f, ct.y + 3.0f); g.fillPath (a);
                g.drawLine (m.getRight() - 1.0f, m.getY() + 1.0f, m.getRight() - 1.0f, m.getBottom() - 1.0f, 1.3f);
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
            if (id >= 10) { if (id - 10 < (int) homes.size()) proc.repoint (t.target, homes[(size_t) (id - 10)]); }
            else if (id == 1) proc.setAmount (ti, 1.0f);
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
        std::vector<uint64_t> homes;
        juce::Rectangle<float> box;
        int hover = -1;
        float appear = 0.0f;
    };

    // the gear's pop-up
    class Extras : public juce::Component
    {
    public:
        explicit Extras (sk::SkProcessorBase& p)
            : note ("Puppeteer passes its sound through untouched. Its connections move the knobs of other plugins on top of where you set them "
                    "(your host's automation is never changed). LFOs and steps that follow the host stay exactly in step in every plugin; "
                    "the other sources follow within a few milliseconds.")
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

//==============================================================================
// The page (860 x 527, everything between the header and the footer): what moves on the left with its own settings under it, what it moves on the right.
class pptui::Page : public juce::Component, private juce::Timer
{
public:
    Page (PuppeteerProcessor& p, std::function<void()> openExtras) : sources (p), settings (p), connections (p), proc (p)
    {
        addAndMakeVisible (sources); addAndMakeVisible (settings); addAndMakeVisible (connections); addAndMakeVisible (gear);
        sources.setBounds (0, 0, 361, 274); settings.setBounds (0, 282, 361, 245); connections.setBounds (371, 0, 489, 527); gear.setBounds (828, 6, 22, 22);
        gear.setTooltip ("More: Lock Randomness, RESEED, and how the link works.");
        gear.onClick = std::move (openExtras);
        startTimerHz (30);
    }
    SourcePanel sources;
    SettingsPanel settings;
    ConnectionsPanel connections;
    Gear gear;
private:
    void timerCallback() override
    {
        if (shared == nullptr) return;
        shared->have = proc.copyView (shared->v) || shared->have;
        for (int s = 0; s < kNumSources; ++s) shared->hist[s][shared->pos] = shared->v.value[s];
        shared->pos = (shared->pos + 1) % Shared::kHist;
        if (shared->have)
        {
            shared->chaosX[shared->cpos] = shared->v.chaosX; shared->chaosY[shared->cpos] = shared->v.chaosY;
            shared->cpos = (shared->cpos + 1) % Shared::kTrail;
            shared->cfill = juce::jmin (Shared::kTrail, shared->cfill + 1);
        }
        // only what moves is drawn again: the picked source's screen at 30 frames, the tiles and the dots at 15
        settings.repaintLive();
        if (++count % 2 == 0) sources.repaintLive();
        connections.tick (count);
        juce::String c; for (auto& t : proc.threads()) c << t.src << ",";
        c << (proc.isLearning() ? "L" : ""); for (int k = 0; k < 4; ++k) c << (int) (proc.ear (k).target != 0);
        if (c != lastC) { lastC = c; sources.repaint(); settings.repaint(); if (auto* e = getParentComponent()) e->repaint (0, getBottom(), 300, 40); }
        if ((int) proc.linked().size() != lastL) { lastL = (int) proc.linked().size(); if (auto* e = getParentComponent()) e->repaint (0, getBottom(), 300, 40); }
    }
    PuppeteerProcessor& proc;
    juce::String lastC;
    int count = 0, lastL = -1;
};

//==============================================================================
PuppeteerEditor::PuppeteerEditor (PuppeteerProcessor& p)
    : Editor (p, { "Puppet", "eer", "one hand, many strings",
                   "PUPPETEER", "MODULATION", { "PUPPETEER" }, sk::ui::Emblem::circles, 3, "BOOK IV", 4, 5 }),
      typed (p)
{
    sharedStore = std::make_unique<Shared>();
    shared = sharedStore.get();
    // a new Puppeteer opens on LFO 1, which runs by itself: the first connection moves at once (a macro would stand at 0)
    sel = juce::jlimit (0, kNumSources - 1, (int) p.apvts.state.getProperty ("selSource", (int) srcLfo));
    shared->sel = sel;
    shared->select = [this] (int s) { select (s); };
    shared->openPicker = [this] (int s, uint64_t target, int ear) { openPicker (s, target, ear); };
    shared->openThreadMenu = [this] (int t, juce::Component* from, juce::Point<float> at) { openThreadMenu (t, from, at); };

    hideTabStrip();
    enableLightMode();   // the light mode key (SkLight.h)
    page = std::make_unique<pptui::Page> (typed, [this] { openExtras(); });
    addAndMakeVisible (*page);
    finish();
    page->setBounds (20, 63, 860, 527);
    page->toFront (false);
    select (sel);
    page->connections.tick (1);
}

PuppeteerEditor::~PuppeteerEditor()
{
    menu.reset();
    picker.reset();
    page.reset();
    shared = nullptr;
    sharedStore.reset();
}

void PuppeteerEditor::select (int s)
{
    sel = juce::jlimit (0, kNumSources - 1, s);
    if (shared != nullptr) shared->sel = sel;
    typed.apvts.state.setProperty ("selSource", sel, nullptr);
    if (page == nullptr) return;
    page->settings.show (sel);
    if (typed.isLearning()) typed.startLearn (sel);   // it goes on waiting, for the one you just picked
    page->sources.repaint();
    page->connections.setAll (false);
    repaint (600, 590, 300, 34);   // the footer names it
}

void PuppeteerEditor::openPicker (int source, uint64_t target, int ear)
{
    if (typed.isLearning()) typed.cancelLearn();
    juce::Component::SafePointer<PuppeteerEditor> safe (this);
    picker = std::make_unique<pptui::Picker> (typed, juce::jlimit (0, kNumSources - 1, source), target, ear,
                                              [safe] { if (safe != nullptr) juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->picker.reset(); safe->repaint(); } }); });
    addAndMakeVisible (*picker);
    picker->setBounds (getLocalBounds());
    picker->toFront (true);
}

void PuppeteerEditor::openThreadMenu (int thread, juce::Component* from, juce::Point<float> at)
{
    juce::Component::SafePointer<PuppeteerEditor> safe (this);
    const auto here = from != nullptr ? getLocalPoint (from, at) : at;
    menu = std::make_unique<pptui::ThreadMenu> (typed, thread, here,
                                                [safe] { if (safe != nullptr) juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->menu.reset(); safe->repaint(); } }); });
    addAndMakeVisible (*menu);
    menu->setBounds (getLocalBounds());
    menu->toFront (true);
}

void PuppeteerEditor::openExtras()
{
    juce::CallOutBox::launchAsynchronously (std::make_unique<pptui::Extras> (proc), getLocalArea (&page->gear, page->gear.getLocalBounds()), this);
}

void PuppeteerEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("PLUGINS");     values.add (juce::String ((int) typed.linked().size()));
    labels.add ("CONNECTIONS"); values.add (juce::String ((int) typed.threads().size()));
    rightLabel = "PICKED";
    rightValue = srcName (sel);
}
