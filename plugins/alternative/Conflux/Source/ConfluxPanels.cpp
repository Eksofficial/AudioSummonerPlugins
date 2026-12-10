// Conflux 1.2: the four secondary tabs of the window (SIGILS, PERFORM, GRIMOIRE, MASTER).
//
// Every panel is a fixed 840 x 500 layout (the window scales it as a whole). The window calls tick() about 30 times
// a second while the panel is visible: tick() copies the engine View, advances the small animations (drifting motes,
// ripples, trails, meters) and repaints. Nothing is allocated while painting or ticking. Parameters are addressed by
// index and changed through the APVTS (with change gestures), like the 1.1.1 editor did.

#include "ConfluxPanels.h"
#include "ConfluxLook.h"
#include <array>
#include <cmath>
#include <functional>
#include <vector>

namespace cfx
{
namespace
{
    namespace L = look;
    using juce::Colour;
    using juce::Graphics;
    using Pt = juce::Point<float>;
    using Rf = juce::Rectangle<float>;

    constexpr int kW = 840, kH = 500;

    inline float clamp01 (float v) { return juce::jlimit (0.0f, 1.0f, v); }
    inline float fract (float v) { return v - std::floor (v); }
    inline float smoothstep3 (float u) { return u * u * (3.0f - 2.0f * u); }
    inline double nowSeconds() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }

    inline juce::Font titleFont (float h, float kern = 0.12f) { return sk::rite::cinzel (h).withExtraKerningFactor (kern); }
    inline juce::Font monoFont (float h) { return sk::rite::mono (h, 0.0f); }

    inline void glowAt (Graphics& g, Pt p, float radius, Colour c, float alpha) { sk::rite::glow (g, p, radius, c, alpha); }

    // the grand Hand's card shape: chamfered corners (the same as the cards on the RITUAL page)
    inline juce::Path chamferPath (Rf r, float k)
    {
        juce::Path p;
        p.startNewSubPath (r.getX() + k, r.getY());
        p.lineTo (r.getRight() - k, r.getY());  p.lineTo (r.getRight(), r.getY() + k);
        p.lineTo (r.getRight(), r.getBottom() - k);  p.lineTo (r.getRight() - k, r.getBottom());
        p.lineTo (r.getX() + k, r.getBottom());  p.lineTo (r.getX(), r.getBottom() - k);
        p.lineTo (r.getX(), r.getY() + k);
        p.closeSubPath();
        return p;
    }

    inline Colour kRed()  { return Colour (0xffc9573f); }
    inline Colour kBlue() { return Colour (0xff6fa8d8); }

    // ---- parameters ----
    inline float pv (sk::SkProcessorBase& p, int i) { return p.getParam (i); }
    inline int pint (sk::SkProcessorBase& p, int i) { return (int) std::lround (p.getParam (i)); }
    inline float pnorm (sk::SkProcessorBase& p, int i)
    {
        const auto& in = p.info (i);
        return clamp01 ((p.getParam (i) - in.lo) / (in.hi - in.lo));
    }

    // one complete gesture over a parameter
    inline void setParam (sk::SkProcessorBase& pr, int index, float plain)
    {
        const auto& in = pr.info (index);
        if (auto* p = pr.state->getParameter (in.id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (in.lo, in.hi, plain)));
            p->endChangeGesture();
        }
    }

    // a drag over a parameter: begin, set, set, ..., end
    struct Drag
    {
        sk::SkProcessorBase* pr = nullptr;
        int idx = -1;

        bool active() const { return idx >= 0; }
        void begin (sk::SkProcessorBase& p, int i)
        {
            end();
            pr = &p; idx = i;
            if (auto* q = pr->state->getParameter (pr->info (idx).id)) q->beginChangeGesture();
        }
        void set (float plain)
        {
            if (idx < 0) return;
            const auto& in = pr->info (idx);
            if (auto* q = pr->state->getParameter (in.id)) q->setValueNotifyingHost (q->convertTo0to1 (juce::jlimit (in.lo, in.hi, plain)));
        }
        void end()
        {
            if (idx < 0) return;
            if (auto* q = pr->state->getParameter (pr->info (idx).id)) q->endChangeGesture();
            idx = -1;
        }
    };

    // ---- a glyph from any seed: a polygon through 3 to 5 of 8 points on a ring (drawn with lines, no allocation) ----
    inline void drawSeedGlyph (Graphics& g, uint32_t seed, Pt c, float r, Colour col, float alpha, float rot)
    {
        uint32_t s = seed != 0 ? seed : 1u;
        auto next = [&s]() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) / 16777216.0f; };
        for (int i = 0; i < 4; ++i) next();
        const int n = 3 + (int) (next() * 3.0f);
        int pts[8], count = 0; bool used[8] = {};
        while (count < n)
        {
            const int k = juce::jmin (7, (int) (next() * 8.0f));
            if (! used[k]) { used[k] = true; ++count; }
        }
        count = 0;
        for (int k = 0; k < 8; ++k) if (used[k]) pts[count++] = k;
        const float th = juce::jmax (1.0f, r * 0.12f);
        g.setColour (col.withAlpha (alpha * 0.35f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, th);
        g.setColour (col.withAlpha (alpha));
        for (int i = 0; i < count; ++i)
        {
            const float a0 = (float) pts[i] / 8.0f * L::kTwoPi + rot, a1 = (float) pts[(i + 1) % count] / 8.0f * L::kTwoPi + rot;
            g.drawLine (c.x + std::sin (a0) * r, c.y - std::cos (a0) * r, c.x + std::sin (a1) * r, c.y - std::cos (a1) * r, th);
        }
        const float dr = juce::jmax (1.2f, r * 0.11f);
        for (int i = 0; i < count; ++i)
        {
            const float a = (float) pts[i] / 8.0f * L::kTwoPi + rot;
            g.fillEllipse (c.x + std::sin (a) * r - dr, c.y - std::cos (a) * r - dr, dr * 2.0f, dr * 2.0f);
        }
        const float cr = juce::jmax (1.2f, r * 0.1f);
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);
    }

    inline uint32_t hashString (const juce::String& s) { return L::hashKey (s.toRawUTF8()); }

    // ---- a little drifting dust behind a panel ----
    struct Motes
    {
        static constexpr int N = 34;
        float x[N] {}, y[N] {}, vx[N] {}, vy[N] {}, ph[N] {}, sz[N] {};
        Colour col[N];

        void init (uint32_t seed)
        {
            uint32_t s = seed | 1u;
            auto rnd = [&s]() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) / 16777216.0f; };
            const Colour cs[3] = { L::kTeal, L::kVioletHi, L::kGoldHi };
            for (int i = 0; i < N; ++i)
            {
                x[i] = rnd() * (float) kW; y[i] = rnd() * (float) kH;
                vx[i] = (rnd() - 0.5f) * 7.0f; vy[i] = -2.0f - rnd() * 6.0f;
                ph[i] = rnd() * 6.28f; sz[i] = 1.2f + rnd() * 2.2f;
                col[i] = cs[i % 3];
            }
        }
        void step (float dt)
        {
            for (int i = 0; i < N; ++i)
            {
                x[i] += vx[i] * dt; y[i] += vy[i] * dt; ph[i] += dt * (0.7f + 0.05f * (float) (i % 7));
                if (y[i] < -4.0f) { y[i] = (float) kH + 4.0f; }
                if (x[i] < -4.0f) x[i] = (float) kW + 4.0f;
                if (x[i] > (float) kW + 4.0f) x[i] = -4.0f;
            }
        }
        void paint (Graphics& g, float strength) const
        {
            for (int i = 0; i < N; ++i)
            {
                const float a = (0.05f + 0.11f * (0.5f + 0.5f * std::sin (ph[i]))) * strength;
                glowAt (g, { x[i], y[i] }, sz[i] * 3.2f, col[i], a);
                g.setColour (col[i].withAlpha (a * 2.2f));
                g.fillEllipse (x[i] - sz[i] * 0.5f, y[i] - sz[i] * 0.5f, sz[i], sz[i]);
            }
        }
    };

    // ---- a pre-rendered layer (grid, labels) drawn at 2x so it stays crisp ----
    struct Layer
    {
        juce::Image img;
        int w = 0, h = 0;
        void rebuild (int width, int height, const std::function<void (Graphics&)>& draw)
        {
            w = width; h = height;
            if (w <= 0 || h <= 0) { img = juce::Image(); return; }
            img = juce::Image (juce::Image::ARGB, w * 2, h * 2, true);
            Graphics ig (img);
            ig.addTransform (juce::AffineTransform::scale (2.0f));
            draw (ig);
        }
        void paint (Graphics& g) const
        {
            if (img.isValid()) g.drawImage (img, 0, 0, w, h, 0, 0, img.getWidth(), img.getHeight());
        }
    };

    //==========================================================================
    // The base of the four panels: the view, a beat counter, the motes and the backdrop.
    class PanelBase : public ConfluxPanel
    {
    public:
        PanelBase (ConfluxProcessor& p, uint32_t seed) : proc (p)
        {
            L::applyPalette();
            setOpaque (true);
            setSize (kW, kH);
            motes.init (seed);
        }

        void tick() override
        {
            const float dt = 1.0f / 30.0f;
            t += dt;
            const bool ok = proc.copyView (view);
            if (ok) everValid = true;
            else if (! everValid) { view = View(); view.beat = fract (t * 2.0f); }   // no engine data yet: a 120 BPM pulse for show
            haveView = ok || everValid;

            // an absolute beat count (since the panel was opened) from the beat phase
            const float ph = clamp01 (view.beat);
            if (! beatInit) { prevPhase = ph; beatInit = true; }
            float d = ph - prevPhase;
            if (d < -0.5f) d += 1.0f;
            if (d > 0.0f && d < 0.5f) beatPos += (double) d;
            prevPhase = ph;

            motes.step (dt);
            onTick();
            repaint();
        }

    protected:
        virtual void onTick() {}

        void paintBackdrop (Graphics& g) const
        {
            g.fillAll (L::kBg);
            g.setGradientFill (juce::ColourGradient (L::kTeal.withAlpha (0.07f), (float) kW * 0.5f, -30.0f, L::kTeal.withAlpha (0.0f), (float) kW * 0.5f, 260.0f, true));
            g.fillRect (0, 0, kW, kH);
            g.setGradientFill (juce::ColourGradient (L::kViolet.withAlpha (0.09f), (float) kW * 0.92f, (float) kH, L::kViolet.withAlpha (0.0f), (float) kW * 0.92f, (float) kH - 280.0f, true));
            g.fillRect (0, 0, kW, kH);
            motes.paint (g, 1.0f);
        }

        // the beat as a soft pulse, 1 on the beat falling to 0
        float beatPulse() const { return std::exp (-clamp01 (view.beat) * 4.5f); }

        void sectionTitle (Graphics& g, const juce::String& text, int x, int y, int w, Colour c = L::kDim) const
        {
            g.setColour (c);
            g.setFont (titleFont (10.5f, 0.24f));
            g.drawText (text.toUpperCase(), x, y, w, 14, juce::Justification::centredLeft, false);
        }

        ConfluxProcessor& proc;
        View view {};
        bool haveView = false, everValid = false, beatInit = false;
        float t = 0.0f, prevPhase = 0.0f;
        double beatPos = 0.0;
        Motes motes;
    };

    //==========================================================================
    // A dial. small: a 24 px ring with the value beside it. medium: a ring with the value in the middle and a name under.
    // big: a glowing orb. Drag up/down (or sideways), wheel, double-click for the default; attaches to its parameter.
    class Dial : public juce::Slider
    {
    public:
        enum Style { mini, medium, big };

        Dial (ConfluxProcessor& p, int param, const juce::String& label, Colour c, Style st = medium)
            : info (p.info (param)), name (label), col (c), style (st)
        {
            setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            setMouseDragSensitivity (190);
            setTooltip (p.paramHelp (param));
            attachment = std::make_unique<juce::SliderParameterAttachment> (*p.state->getParameter (info.id), *this, nullptr);
            setDoubleClickReturnValue (true, info.def);
            bipolar = info.lo < 0.0f && info.hi > 0.0f;
        }

        float lit = 0.0f;        // 0..1: set by the panel to make the dial glow with what the engine does
        float engine = -1.0f;    // 0..1: the value the engine sees (a thin second arc), or -1

        void paint (Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const float norm = clamp01 ((float) valueToProportionOfLength (getValue()));
            const float zero = bipolar ? clamp01 ((float) valueToProportionOfLength (0.0)) : 0.0f;
            const bool hot = isMouseOverOrDragging();
            const float from = -L::kPi * 0.75f, to = L::kPi * 0.75f;
            const float tt = (float) nowSeconds();
            if (style == mini) paintSmall (g, b, norm, zero, hot, from, to);
            else if (style == medium) paintMedium (g, b, norm, zero, hot, from, to);
            else paintBig (g, b, norm, zero, hot, from, to, tt);
        }

    private:
        void arcs (Graphics& g, Pt c, float R, float norm, float zero, float from, float to, float thick, bool dimmed) const
        {
            const float a0 = from + (to - from) * juce::jmin (norm, zero), a1 = from + (to - from) * juce::jmax (norm, zero);
            sk::rite::arc (g, c, R, from, to, L::kLine, thick * 0.7f);
            if (a1 - a0 > 0.001f)
            {
                sk::rite::arc (g, c, R, a0, a1, col.withAlpha (dimmed ? 0.12f : 0.22f), thick * 1.8f);
                sk::rite::arc (g, c, R, a0, a1, col, thick);
            }
        }

        void paintSmall (Graphics& g, Rf b, float norm, float zero, bool hot, float from, float to) const
        {
            const float R = 8.5f;
            const Pt c (12.0f, b.getCentreY());
            glowAt (g, c, R * 1.6f, col, 0.03f + 0.16f * lit + (hot ? 0.06f : 0.0f));   // (1.5: a quieter glow)
            arcs (g, c, R, norm, zero, from, to, 2.0f, false);
            const float a = from + (to - from) * norm;
            const Pt tip = sk::rite::onCircle (c, R, a);
            g.setColour (hot ? L::kInk : L::kGoldHi);
            g.fillEllipse (tip.x - 2.0f, tip.y - 2.0f, 4.0f, 4.0f);
            const auto txt = skc::formatValue (info, getValue());
            g.setColour (hot ? L::kInk : L::kGoldHi.withAlpha (0.9f));
            if (name.isNotEmpty())
            {
                g.setFont (titleFont (7.5f, 0.12f)); g.setColour (L::kDim);
                g.drawText (name.toUpperCase(), Rf (27.0f, 1.0f, b.getWidth() - 27.0f, 10.0f), juce::Justification::centredLeft, false);
                g.setFont (monoFont (9.0f)); g.setColour (hot ? L::kInk : L::kGoldHi.withAlpha (0.9f));
                g.drawText (txt, Rf (27.0f, 11.0f, b.getWidth() - 27.0f, 12.0f), juce::Justification::centredLeft, false);
            }
            else
            {
                g.setFont (monoFont (9.5f));
                g.drawText (txt, Rf (27.0f, 0.0f, b.getWidth() - 27.0f, b.getHeight()), juce::Justification::centredLeft, false);
            }
        }

        void paintMedium (Graphics& g, Rf b, float norm, float zero, bool hot, float from, float to) const
        {
            const Pt c (b.getCentreX(), 33.0f);
            const float R = 24.0f;
            g.setColour (L::kBg.withAlpha (0.88f));
            g.fillEllipse (c.x - R - 5.0f, c.y - R - 5.0f, (R + 5.0f) * 2.0f, (R + 5.0f) * 2.0f);
            glowAt (g, c, R * 1.4f, col, 0.04f + 0.14f * lit + (hot ? 0.05f : 0.0f));
            arcs (g, c, R, norm, zero, from, to, 2.2f, false);
            for (int k = 0; k <= 6; ++k)
            {
                const float a = from + (to - from) * (float) k / 6.0f;
                g.setColour (L::kLine.withAlpha (0.9f));
                g.drawLine (juce::Line<float> (sk::rite::onCircle (c, R + 4.0f, a), sk::rite::onCircle (c, R + 7.0f, a)), 1.0f);
            }
            const Pt tip = sk::rite::onCircle (c, R, from + (to - from) * norm);
            glowAt (g, tip, 6.0f, col, 0.25f);
            g.setColour (L::kGoldHi);
            g.fillEllipse (tip.x - 2.6f, tip.y - 2.6f, 5.2f, 5.2f);
            const auto txt = skc::formatValue (info, getValue());
            g.setColour (hot ? L::kInk : L::kGoldHi.withAlpha (0.9f));
            g.setFont (monoFont (txt.length() > 6 ? 8.5f : 10.0f));
            g.drawText (txt, Rf (c.x - 22.0f, c.y - 7.0f, 44.0f, 14.0f), juce::Justification::centred, false);
            g.setColour (hot ? L::kInk : L::kDim);
            g.setFont (titleFont (10.0f, 0.1f));
            g.drawText (name.toUpperCase(), Rf (0.0f, 64.0f, b.getWidth(), 14.0f), juce::Justification::centred, false);
        }

        void paintBig (Graphics& g, Rf b, float norm, float zero, bool hot, float from, float to, float tt) const
        {
            const float R = 40.0f;
            const Pt c (b.getCentreX(), R + 8.0f);
            const float breathe = 0.5f + 0.5f * std::sin (tt * 1.7f + (float) col.getARGB() * 0.0001f);
            // aura
            glowAt (g, c, R * 1.6f, col, 0.04f + 0.05f * breathe + 0.14f * lit + (hot ? 0.05f : 0.0f) + 0.08f * norm * norm);
            // the orb
            const float orbR = 20.0f + 11.0f * norm;
            g.setGradientFill (juce::ColourGradient (col.brighter (0.5f).withAlpha (0.35f + 0.5f * norm), c.x - orbR * 0.3f, c.y - orbR * 0.4f,
                                                     col.darker (1.4f).withAlpha (0.9f), c.x + orbR * 0.6f, c.y + orbR * 0.8f, true));
            g.fillEllipse (c.x - orbR, c.y - orbR, orbR * 2.0f, orbR * 2.0f);
            g.setColour (col.withAlpha (0.35f + 0.4f * breathe * norm));
            g.drawEllipse (c.x - orbR, c.y - orbR, orbR * 2.0f, orbR * 2.0f, 1.2f);
            glowAt (g, { c.x - orbR * 0.35f, c.y - orbR * 0.45f }, orbR * 0.6f, L::kInk, 0.16f);
            // slow orbiting spark
            const Pt sp = sk::rite::onCircle (c, orbR + 5.0f, tt * (0.6f + 1.4f * norm));
            glowAt (g, sp, 4.5f, col, 0.2f);
            g.setColour (L::kGoldHi.withAlpha (0.9f));
            g.fillEllipse (sp.x - 1.4f, sp.y - 1.4f, 2.8f, 2.8f);
            // the ring
            arcs (g, c, R, norm, zero, from, to, 2.6f, false);
            if (engine >= 0.0f)
            {
                const float ea = from + (to - from) * clamp01 (engine);
                const Pt ep = sk::rite::onCircle (c, R - 5.0f, ea);
                g.setColour (L::kInk.withAlpha (0.55f));
                g.fillEllipse (ep.x - 1.6f, ep.y - 1.6f, 3.2f, 3.2f);
            }
            const Pt tip = sk::rite::onCircle (c, R, from + (to - from) * norm);
            glowAt (g, tip, 7.0f, col, 0.3f);
            g.setColour (L::kGoldHi);
            g.fillEllipse (tip.x - 3.0f, tip.y - 3.0f, 6.0f, 6.0f);
            // value and name
            g.setColour (L::kInk);
            g.setFont (monoFont (12.0f));
            g.drawText (skc::formatValue (info, getValue()), Rf (c.x - 30.0f, c.y - 8.0f, 60.0f, 16.0f), juce::Justification::centred, false);
            g.setColour (hot ? L::kInk : col.brighter (0.4f));
            g.setFont (titleFont (13.0f, 0.18f));
            g.drawText (name.toUpperCase(), Rf (0.0f, c.y + R + 6.0f, b.getWidth(), 16.0f), juce::Justification::centred, false);
        }

        const sk::ParamInfo& info;
        juce::String name;
        Colour col;
        Style style;
        bool bipolar = false;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
    };

    //==========================================================================
    // A toggle: a small lamp and a name, glowing when on.
    class Lamp : public juce::Button
    {
    public:
        Lamp (ConfluxProcessor& p, int param, const juce::String& label, Colour c, bool box = true)
            : juce::Button (label), col (c), boxed (box)
        {
            setClickingTogglesState (true);
            setTooltip (p.paramHelp (param));
            attachment = std::make_unique<juce::ButtonParameterAttachment> (*p.state->getParameter (p.info (param).id), *this, nullptr);
        }

        void paintButton (Graphics& g, bool over, bool down) override
        {
            const auto b = getLocalBounds().toFloat().reduced (1.0f);
            const bool on = getToggleState();
            const float tt = (float) nowSeconds();
            if (boxed)
            {
                g.setColour (on ? col.withAlpha (down ? 0.34f : 0.2f) : L::kBg.withAlpha (0.9f));
                g.fillRoundedRectangle (b, 4.0f);
                g.setColour (on || over ? col : L::kLine);
                g.drawRoundedRectangle (b, 4.0f, on ? 1.6f : 1.1f);
                if (on) glowAt (g, b.getCentre(), b.getWidth() * 0.6f, col, 0.09f + 0.04f * std::sin (tt * 2.0f));
                const Pt lamp (b.getX() + 14.0f, b.getCentreY());
                if (on) glowAt (g, lamp, 11.0f, col, 0.65f);
                g.setColour (on ? col.brighter (0.4f) : L::kLine);
                g.fillEllipse (lamp.x - 3.5f, lamp.y - 3.5f, 7.0f, 7.0f);
                g.setColour (on || over ? L::kInk : L::kGoldHi.withAlpha (0.8f));
                g.setFont (titleFont (10.5f, 0.14f));
                g.drawText (getButtonText().toUpperCase(), b.withTrimmedLeft (28.0f), juce::Justification::centredLeft, false);
            }
            else
            {
                // compact: a lamp and a short word
                const Pt lamp (b.getX() + 8.0f, b.getCentreY());
                if (on) glowAt (g, lamp, 9.0f, col, 0.6f);
                g.setColour (on ? col.brighter (0.4f) : L::kLine);
                g.fillEllipse (lamp.x - 3.0f, lamp.y - 3.0f, 6.0f, 6.0f);
                g.setColour (on || over ? L::kInk : L::kDim);
                g.setFont (titleFont (9.0f, 0.14f));
                g.drawText (getButtonText().toUpperCase(), b.withTrimmedLeft (18.0f), juce::Justification::centredLeft, false);
            }
        }

    private:
        Colour col;
        bool boxed;
        std::unique_ptr<juce::ButtonParameterAttachment> attachment;
    };

    //==========================================================================
    // A choice: click for a menu of every option, wheel to step.
    class ChoiceBox : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        ChoiceBox (ConfluxProcessor& p, int param, Colour c, const juce::String& suffixText = {}, const juce::String& prefixText = {})
            : proc (p), index (param), col (c), suffix (suffixText), prefix (prefixText)
        {
            setTooltip (p.paramHelp (param));
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }

        void paint (Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat().reduced (0.5f);
            const bool hot = isMouseOver();
            g.setColour (L::kBg.withAlpha (0.8f));
            g.fillRoundedRectangle (b, 3.0f);
            if (hot) glowAt (g, b.getCentre(), b.getWidth() * 0.5f, col, 0.07f);
            g.setColour (hot ? col : L::kLine);
            g.drawRoundedRectangle (b, 3.0f, 1.0f);
            const auto& in = proc.info (index);
            const int cur = juce::jlimit (0, in.numChoices - 1, pint (proc, index));
            g.setColour (hot ? L::kInk : L::kGoldHi.withAlpha (0.92f));
            g.setFont (titleFont (9.5f, 0.1f));
            g.drawFittedText ((prefix + juce::String (in.choices[cur]) + suffix).toUpperCase(), getLocalBounds().reduced (6, 0).withTrimmedRight (8), juce::Justification::centredLeft, 1, 0.7f);
            const float cx = b.getRight() - 7.0f, cy = b.getCentreY();
            g.setColour (hot ? col : L::kDim);
            g.drawLine (cx - 2.5f, cy - 1.5f, cx, cy + 1.5f, 1.2f);
            g.drawLine (cx, cy + 1.5f, cx + 2.5f, cy - 1.5f, 1.2f);
        }

        void mouseDown (const juce::MouseEvent&) override
        {
            const auto& in = proc.info (index);
            const int cur = pint (proc, index);
            juce::PopupMenu m;
            for (int i = 0; i < in.numChoices; ++i) m.addItem (i + 1, juce::String (in.choices[i]), true, i == cur);
            juce::Component::SafePointer<ChoiceBox> safe (this);
            m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
            {
                if (safe == nullptr || r < 1) return;
                setParam (safe->proc, safe->index, (float) (r - 1));
                safe->repaint();
            });
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
        {
            const auto& in = proc.info (index);
            const int cur = pint (proc, index), step = w.deltaY > 0 ? -1 : 1;
            if (w.deltaY != 0.0f) setParam (proc, index, (float) juce::jlimit (0, in.numChoices - 1, cur + step));
        }

    private:
        ConfluxProcessor& proc;
        int index;
        Colour col;
        juce::String suffix, prefix;
    };

    //==========================================================================
    // A target chooser (what a Sigil, macro or pad axis drives): a menu grouped by Invocation, like the 1.1.1 window.
    class TargetBox : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        TargetBox (ConfluxProcessor& p, int param, Colour c) : proc (p), index (param), col (c)
        {
            setTooltip ("What this drives. Click to choose.");
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }

        void paint (Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat().reduced (0.5f);
            const bool hot = isMouseOver();
            const int cur = juce::jlimit (0, kNumTargets, pint (proc, index));
            const Colour tc = colourOf (cur);
            g.setColour (L::kBg.withAlpha (0.8f));
            g.fillRoundedRectangle (b, 3.0f);
            if (cur > 0) glowAt (g, { b.getX() + 8.0f, b.getCentreY() }, 12.0f, tc, 0.22f);
            g.setColour (hot ? col : L::kLine);
            g.drawRoundedRectangle (b, 3.0f, 1.0f);
            // a small diamond in the colour of the discipline
            const Pt d (b.getX() + 9.0f, b.getCentreY());
            juce::Path p;
            p.addQuadrilateral (d.x, d.y - 3.4f, d.x + 3.4f, d.y, d.x, d.y + 3.4f, d.x - 3.4f, d.y);
            g.setColour (cur > 0 ? tc : L::kLine);
            g.fillPath (p);
            g.setColour (cur > 0 ? (hot ? L::kInk : L::kGoldHi.withAlpha (0.92f)) : L::kDim);
            g.setFont (titleFont (9.0f, 0.06f));
            g.drawFittedText (cur > 0 ? juce::String (kTargets[cur]).toUpperCase() : juce::String ("NO TARGET"), getLocalBounds().withTrimmedLeft (18).withTrimmedRight (4), juce::Justification::centredLeft, 1, 0.65f);
        }

        void mouseDown (const juce::MouseEvent&) override
        {
            const int cur = pint (proc, index);
            juce::PopupMenu m;
            m.addItem (1, "Nothing", true, cur == 0);
            auto stripped = [] (int i) { return juce::String (kTargets[i + 1]).fromFirstOccurrenceOf (": ", false, false); };
            // only the Invocations that are loaded now (standing in the ring or the lane), plus the one this already drives
            bool loaded[kNumInv] = {};
            for (int k = 0; k < kPlaces; ++k)
            {
                const int v = pint (proc, k < kSlots ? pSlot0 + k : pLane0 + (k - kSlots));
                if (v > 0 && v - 1 < kNumInv) loaded[v - 1] = true;
            }
            const int curInv = cur > 0 ? targetInv (cur - 1) : -1;
            if (curInv >= 0) loaded[curInv] = true;
            for (int inv = 0; inv < kNumInv; ++inv)
            {
                if (! loaded[inv]) continue;
                juce::PopupMenu sub;
                int n = 0;
                for (int i = 0; i < kNumTargets; ++i)
                    if (targetInv (i) == inv) { sub.addColouredItem (2 + i, stripped (i), L::invColour (inv), true, cur == i + 1); ++n; }
                if (n > 0) m.addSubMenu (kInvNames[inv], sub);
            }
            if (! (loaded[0] || loaded[1] || loaded[2] || loaded[3] || loaded[4] || loaded[5] || loaded[6] || loaded[7] || loaded[8] || loaded[9] || loaded[10] || loaded[11] || loaded[12] || loaded[13] || loaded[14] || loaded[15] || loaded[16] || loaded[17] || loaded[18]))
                m.addItem (1000, "(no Invocations loaded: place some on the ring first)", false, false);
            juce::PopupMenu sig, mas;
            for (int i = 0; i < kNumTargets; ++i)
            {
                if (targetInv (i) >= 0) continue;
                const juce::String full (kTargets[i + 1]);
                if (full.startsWith ("Sigil")) sig.addItem (2 + i, stripped (i), true, cur == i + 1);
                else                           mas.addItem (2 + i, stripped (i), true, cur == i + 1);
            }
            m.addSeparator();
            m.addSubMenu ("Sigil rates", sig);
            m.addSubMenu ("Master", mas);
            juce::Component::SafePointer<TargetBox> safe (this);
            m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
            {
                if (safe == nullptr || r < 1) return;
                setParam (safe->proc, safe->index, r == 1 ? 0.0f : (float) (r - 1));
                safe->repaint();
            });
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }

    private:
        static Colour colourOf (int targetValue)
        {
            if (targetValue <= 0) return L::kDim;
            const int inv = targetInv (targetValue - 1);
            if (inv >= 0) return L::invColour (inv);
            return L::kGoldHi;
        }
        ConfluxProcessor& proc;
        int index;
        Colour col;
    };

    //==========================================================================
    // SIGILS
    //==========================================================================
    constexpr int kHist = 56;

    // one Sigil: its value orb and trail, shape, sync, rate, three targets with depths; the Omen's source; the drawn curve
    class SigilCard : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        static constexpr int kCardW = 204, kCardH = 188;

        SigilCard (ConfluxProcessor& p, int sigil)
            : proc (p), s (sigil),
              shape (p, sigShapeParam (sigil), L::kVioletHi),
              sync (p, sigSyncParam (sigil), L::kVioletHi),
              rate (p, sigRateParam (sigil), "Rate", L::kVioletHi, Dial::mini)
        {
            setTooltip (kSigilDesc[sigil]);
            addAndMakeVisible (shape); addAndMakeVisible (sync); addAndMakeVisible (rate);
            for (int k = 0; k < 3; ++k)
            {
                tgt[k] = std::make_unique<TargetBox> (p, sigTargetParam (sigil, k), L::kViolet);
                depth[k] = std::make_unique<Dial> (p, sigDepthParam (sigil, k), "", L::kViolet, Dial::mini);
                addAndMakeVisible (*tgt[k]); addAndMakeVisible (*depth[k]);
            }
            if (s == 6)
            {
                omenSrc = std::make_unique<ChoiceBox> (p, pSgOmenSrc, L::kTeal, juce::String(), juce::String ("Reads  "));
                addAndMakeVisible (*omenSrc);
            }
            for (auto& h : hist) h = 0.0f;
            shape.setBounds (8, 28, 60, 18);
            sync.setBounds (72, 28, 46, 18);
            rate.setBounds (122, 26, 74, 24);
            for (int k = 0; k < 3; ++k) { tgt[k]->setBounds (8, 108 + 26 * k, 112, 22); depth[k]->setBounds (126, 108 + 26 * k - 1, 72, 24); }
            if (omenSrc != nullptr) omenSrc->setBounds (8, 88, 188, 16);
        }

        // 30 Hz: the Sigil's value, from the engine (or a lazy preview without data)
        void update (float value, bool haveData, float t)
        {
            if (! haveData) value = 0.5f + 0.4f * std::sin (t * (0.6f + 0.17f * (float) s) + (float) s);
            val = clamp01 (value);
            head = (head + 1) % kHist;
            hist[head] = val;
            pulse = juce::jmax (pulse * 0.88f, val);
            if (isCurve()) trackPlayhead();
            else playPhase = 0.0f;
            // keep the lit dials in step with the value
            rate.lit = val;
            for (int k = 0; k < 3; ++k) depth[k]->lit = tgtOn (k) ? val : 0.0f;
        }

        void paint (Graphics& g) override
        {
            const float tt = (float) nowSeconds();
            const auto b = getLocalBounds().toFloat().reduced (0.5f);
            g.setGradientFill (juce::ColourGradient (Colour (0xff10161a), 0.0f, 0.0f, Colour (0xff0b0f13), 0.0f, (float) kCardH, false));
            const auto cardPath = chamferPath (b, 5.0f);
            g.fillPath (cardPath);
            glowAt (g, { b.getRight() - 14.0f, 14.0f }, 70.0f, L::kViolet, 0.04f + 0.14f * val);
            g.setColour (L::kLine.interpolatedWith (L::kViolet, 0.25f + 0.55f * val));
            g.strokePath (cardPath, juce::PathStrokeType (1.0f));

            // header: the Sigil's own glyph (turning slowly), its name, the orb and the number
            drawSeedGlyph (g, hashString (kSigilNames[s]), { 16.0f, 14.0f }, 7.0f, L::kVioletHi, 0.55f + 0.4f * val, tt * 0.25f);
            g.setColour (L::kVioletHi);
            g.setFont (titleFont (12.0f, 0.2f));
            g.drawText (juce::String (kSigilNames[s]).toUpperCase(), 30, 4, 110, 20, juce::Justification::centredLeft, false);
            const Pt orb ((float) kCardW - 16.0f, 14.0f);
            const float breath = 0.5f + 0.5f * std::sin (tt * 3.0f + (float) s);
            glowAt (g, orb, 12.0f + 8.0f * val, L::kVioletHi, 0.25f + 0.4f * val + 0.06f * breath);
            g.setColour (L::kVioletHi.withAlpha (0.35f + 0.6f * val));
            const float orbR = 3.0f + 3.5f * val;
            g.fillEllipse (orb.x - orbR, orb.y - orbR, orbR * 2.0f, orbR * 2.0f);
            g.setColour (L::kInk.withAlpha (0.85f));
            g.fillEllipse (orb.x - 1.2f, orb.y - 1.2f, 2.4f, 2.4f);
            g.setColour (L::kDim);
            g.setFont (monoFont (9.5f));
            g.drawText (juce::String (val, 2), (int) orb.x - 56, 4, 38, 20, juce::Justification::centredRight, false);

            // the scope or the curve
            const auto r = scopeRect();
            g.setColour (Colour (0xff07090c));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (L::kLine.withAlpha (0.7f));
            g.drawRoundedRectangle (r, 3.0f, 1.0f);
            for (int k = 1; k < 4; ++k)
            {
                g.setColour (Colour (0xff1d2a2c).withAlpha (0.8f));
                g.fillRect (r.getX() + 1.0f, r.getY() + r.getHeight() * (float) k / 4.0f, r.getWidth() - 2.0f, 1.0f);
            }
            if (isCurve()) paintCurve (g, r, tt); else paintScope (g, r, tt);
        }

        void mouseMove (const juce::MouseEvent& e) override
        {
            const int h = isCurve() ? nearestPoint (e.position) : -1;
            if (h != hoverPt) { hoverPt = h; repaint(); }
        }
        void mouseExit (const juce::MouseEvent&) override { if (hoverPt != -1) { hoverPt = -1; repaint(); } }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (! isCurve()) return;
            dragPt = nearestPoint (e.position);
            if (dragPt >= 0) { curveDrag.begin (proc, pSgCurve0 + dragPt); dragTo (e.position); }
        }
        void mouseDrag (const juce::MouseEvent& e) override { if (dragPt >= 0) dragTo (e.position); }
        void mouseUp (const juce::MouseEvent&) override { curveDrag.end(); dragPt = -1; }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            if (! isCurve()) return;
            const int k = nearestPoint (e.position);
            if (k >= 0) setParam (proc, pSgCurve0 + k, 50.0f);
        }

    private:
        bool isCurve() const { return pint (proc, sigShapeParam (s)) == 3; }
        bool tgtOn (int k) const { return pint (proc, sigTargetParam (s, k)) > 0; }
        Rf scopeRect() const { return Rf (8.0f, 54.0f, (float) kCardW - 16.0f, s == 6 ? 32.0f : 50.0f); }

        float curvePoint (int k) const { return clamp01 (pv (proc, pSgCurve0 + k) / 100.0f); }
        float curveAt (float ph) const
        {
            const float x = clamp01 (ph) * 7.0f;
            const int k = juce::jmin (6, (int) x);
            const float u = smoothstep3 (x - (float) k);
            const float a = curvePoint (k), b = curvePoint (k + 1);
            return a + (b - a) * u;
        }
        Pt curveXY (const Rf& r, int k) const
        {
            return { r.getX() + 10.0f + (r.getWidth() - 20.0f) * (float) k / 7.0f, r.getBottom() - 6.0f - curvePoint (k) * (r.getHeight() - 12.0f) };
        }
        int nearestPoint (Pt p) const
        {
            const auto r = scopeRect();
            if (! r.expanded (6.0f).contains (p)) return -1;
            int best = -1; float bd = 18.0f;
            for (int k = 0; k < 8; ++k)
            {
                const auto q = curveXY (r, k);
                const float d = std::abs (q.x - p.x) * 1.0f + std::abs (q.y - p.y) * 0.35f;
                if (d < bd) { bd = d; best = k; }
            }
            return best;
        }
        void dragTo (Pt p)
        {
            const auto r = scopeRect();
            curveDrag.set (clamp01 ((r.getBottom() - 6.0f - p.y) / (r.getHeight() - 12.0f)) * 100.0f);
            repaint();
        }

        // the playhead of a curve-shaped Sigil: from where its output sits on the curve, a little ahead of last time
        void trackPlayhead()
        {
            float best = playPhase, bestErr = 1e9f;
            for (int i = 0; i <= 24; ++i)
            {
                const float d = (float) i / 96.0f, ph = fract (playPhase + d);
                const float err = std::abs (curveAt (ph) - val) + d * 0.35f;
                if (err < bestErr) { bestErr = err; best = ph; }
            }
            playPhase = best;
        }

        void paintScope (Graphics& g, const Rf& r, float tt)
        {
            const float x0 = r.getX() + 4.0f, x1 = r.getRight() - 6.0f, y0 = r.getBottom() - 5.0f, hh = r.getHeight() - 10.0f;
            path.clear();
            for (int i = 0; i < kHist; ++i)
            {
                const float v = hist[(head + 1 + i) % kHist];
                const float x = x0 + (x1 - x0) * (float) i / (float) (kHist - 1), y = y0 - v * hh;
                if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
            }
            fillPath.clear();
            fillPath = path;
            fillPath.lineTo (x1, y0); fillPath.lineTo (x0, y0); fillPath.closeSubPath();
            g.setGradientFill (juce::ColourGradient (L::kViolet.withAlpha (0.0f), x0, 0.0f, L::kViolet.withAlpha (0.30f), x1, 0.0f, false));
            g.fillPath (fillPath);
            g.setGradientFill (juce::ColourGradient (L::kVioletHi.withAlpha (0.0f), x0, 0.0f, L::kVioletHi.withAlpha (0.3f), x1, 0.0f, false));
            g.strokePath (path, juce::PathStrokeType (4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setGradientFill (juce::ColourGradient (L::kVioletHi.withAlpha (0.0f), x0, 0.0f, L::kVioletHi, x1, 0.0f, false));
            g.strokePath (path, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            const Pt hp (x1, y0 - hist[head] * hh);
            glowAt (g, hp, 11.0f + 6.0f * pulse, L::kVioletHi, 0.5f + 0.3f * (0.5f + 0.5f * std::sin (tt * 6.0f)));
            g.setColour (L::kInk);
            g.fillEllipse (hp.x - 2.4f, hp.y - 2.4f, 4.8f, 4.8f);
        }

        void paintCurve (Graphics& g, const Rf& r, float tt)
        {
            g.setColour (L::kDim.withAlpha (0.8f));
            g.setFont (titleFont (7.5f, 0.2f));
            g.drawText (s == 7 ? "THE DRAWN CURVE" : "CURVE (SHARED WITH THE SCRIBE)", r.withTrimmedLeft (5.0f).withHeight (10.0f).translated (0.0f, 1.0f), juce::Justification::centredLeft, false);
            path.clear();
            Pt prev;
            for (int k = 0; k < 8; ++k)
            {
                const Pt q = curveXY (r, k);
                if (k == 0) path.startNewSubPath (q);
                else path.cubicTo ((prev.x + q.x) * 0.5f, prev.y, (prev.x + q.x) * 0.5f, q.y, q.x, q.y);
                prev = q;
            }
            fillPath = path;
            const Pt last = curveXY (r, 7), first = curveXY (r, 0);
            fillPath.lineTo (last.x, r.getBottom() - 2.0f); fillPath.lineTo (first.x, r.getBottom() - 2.0f); fillPath.closeSubPath();
            g.setGradientFill (juce::ColourGradient (L::kViolet.withAlpha (0.32f), 0.0f, r.getY(), L::kViolet.withAlpha (0.0f), 0.0f, r.getBottom(), false));
            g.fillPath (fillPath);
            g.setColour (L::kVioletHi.withAlpha (0.28f));
            g.strokePath (path, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (L::kVioletHi);
            g.strokePath (path, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            // playhead
            const float px = first.x + (last.x - first.x) * playPhase;
            const float py = r.getBottom() - 6.0f - val * (r.getHeight() - 12.0f);
            g.setGradientFill (juce::ColourGradient (L::kGoldHi.withAlpha (0.0f), px, r.getY(), L::kGoldHi.withAlpha (0.55f), px, py, false));
            g.fillRect (px - 0.5f, r.getY() + 1.0f, 1.0f, r.getHeight() - 2.0f);
            glowAt (g, { px, py }, 12.0f, L::kGoldHi, 0.55f + 0.2f * std::sin (tt * 7.0f));
            g.setColour (L::kInk);
            g.fillEllipse (px - 2.4f, py - 2.4f, 4.8f, 4.8f);
            // the eight points
            for (int k = 0; k < 8; ++k)
            {
                const Pt q = curveXY (r, k);
                const bool hot = k == hoverPt || k == dragPt;
                glowAt (g, q, hot ? 13.0f : 8.0f, L::kVioletHi, hot ? 0.65f : 0.3f);
                g.setColour (hot ? L::kInk : L::kVioletHi);
                g.fillEllipse (q.x - (hot ? 4.0f : 3.0f), q.y - (hot ? 4.0f : 3.0f), hot ? 8.0f : 6.0f, hot ? 8.0f : 6.0f);
            }
        }

        ConfluxProcessor& proc;
        int s;
        ChoiceBox shape, sync;
        Dial rate;
        std::unique_ptr<TargetBox> tgt[3];
        std::unique_ptr<Dial> depth[3];
        std::unique_ptr<ChoiceBox> omenSrc;
        float hist[kHist] {};
        int head = 0;
        float val = 0.0f, pulse = 0.0f, playPhase = 0.0f;
        int hoverPt = -1, dragPt = -1;
        Drag curveDrag;
        juce::Path path, fillPath;
    };

    // A step Pattern: 16 clickable steps with a playhead locked to the beat. It belongs to no Invocation: choose what it
    // drives (the Stammer's, the Halt's or the Tremor's steps, or any control) and how long a step is.
    class StepRow : public juce::Component
    {
    public:
        StepRow (ConfluxProcessor& p, int pattern)
            : proc (p), pat (pattern),
              drive (p, patParam (pattern, 1), L::kVioletHi),
              div (p, patParam (pattern, 4), L::kVioletHi),
              tgt (p, patParam (pattern, 2), L::kViolet),
              depth (p, patParam (pattern, 3), "", L::kViolet, Dial::mini),
              lenD (p, patExtraParam (pattern, 0), "", L::kVioletHi, Dial::mini),
              rotD (p, patExtraParam (pattern, 1), "", L::kVioletHi, Dial::mini),
              chanceD (p, patExtraParam (pattern, 2), "", L::kVioletHi, Dial::mini),
              shapeB (p, patExtraParam (pattern, 3), L::kVioletHi)
        {
            addAndMakeVisible (drive); addAndMakeVisible (div); addAndMakeVisible (tgt); addAndMakeVisible (depth);
            addAndMakeVisible (lenD); addAndMakeVisible (rotD); addAndMakeVisible (chanceD); addAndMakeVisible (shapeB);   // (1.11)
            lenD.setBounds (640, 10, 50, 26); rotD.setBounds (690, 10, 50, 26); chanceD.setBounds (740, 10, 50, 26);
            shapeB.setBounds (794, 16, 46, 18);
            drive.setBounds (0, 16, 104, 18);
            div.setBounds (108, 16, 52, 18);
            tgt.setBounds (166, 16, 128, 18);
            depth.setBounds (298, 10, 80, 26);
            tgt.setTooltip ("The control this Pattern pushes up and down with its steps.");
            drive.setTooltip ("What this Pattern drives: Off, the Stammer's steps, the Halt's stops, the Tremor's shape, or any control.");
            div.setTooltip ("The length of one step, as a beat division.");
            refreshVisibility();
        }

        void setBeat (double beatPosNow, float beatPhase) { beatPosition = beatPosNow; phase = beatPhase; refreshVisibility(); }

        void paint (Graphics& g) override
        {
            const float tt = (float) nowSeconds();
            const bool on = pint (proc, patParam (pat, 1)) != 0;
            g.setColour (on ? L::kVioletHi : L::kDim);
            g.setFont (titleFont (11.0f, 0.14f));
            g.drawText ("PATTERN " + juce::String (pat + 1), 0, 1, 132, 14, juce::Justification::centredLeft, false);

            const int n = 16;
            const int plen = juce::jlimit (1, 16, pint (proc, patExtraParam (pat, 0)));
            g.setFont (titleFont (7.5f, 0.1f));
            g.setColour (L::kDim);
            g.drawText ("LENGTH", 640, 0, 50, 9, juce::Justification::centred, false);
            g.drawText ("ROTATE", 690, 0, 50, 9, juce::Justification::centred, false);
            g.drawText ("CHANCE", 740, 0, 50, 9, juce::Justification::centred, false);
            g.drawText ("SHAPE", 794, 4, 46, 9, juce::Justification::centred, false);
            const auto area = stepsArea();
            const float cw = area.getWidth() / (float) n, gap = 3.0f;
            const int cur = (((int) std::floor (beatPosition / stepBeats()) % plen) + plen) % plen;
            const int rot = pint (proc, patExtraParam (pat, 1));
            const float alpha0 = on ? 1.0f : 0.5f;
            for (int i = 0; i < n; ++i)
            {
                const float alpha = i < plen ? alpha0 : alpha0 * 0.3f;   // steps past the Length do not play
                Rf c (area.getX() + cw * (float) i + gap * 0.5f, area.getY(), cw - gap, area.getHeight());
                const bool lit = i < plen && bit (((i + plen) - (rot % plen)) % plen);
                const bool here = i == cur;
                const bool groupStart = (i % 4) == 0;
                if (lit)
                {
                    g.setGradientFill (juce::ColourGradient (L::kViolet.withAlpha (0.75f * alpha), c.getX(), c.getY(), L::kViolet.darker (0.8f).withAlpha (0.55f * alpha), c.getX(), c.getBottom(), false));
                    g.fillRoundedRectangle (c, 2.5f);
                    glowAt (g, c.getCentre(), cw * 0.9f, L::kVioletHi, 0.10f * alpha);
                    g.setColour (L::kVioletHi.withAlpha (0.9f * alpha));
                }
                else
                {
                    g.setColour (L::kBg.withAlpha (0.85f));
                    g.fillRoundedRectangle (c, 2.5f);
                    g.setColour (groupStart ? Colour (0xff3a4a4c) : L::kLine);
                }
                g.drawRoundedRectangle (c, 2.5f, 1.0f);
                if (here)
                {
                    const float flash = 0.5f + 0.5f * std::sin (tt * 12.0f);
                    glowAt (g, c.getCentre(), cw * 1.3f + 8.0f, L::kGoldHi, (lit ? 0.5f : 0.28f) * (0.7f + 0.3f * flash));
                    g.setColour (L::kGoldHi.withAlpha (lit ? 0.95f : 0.7f));
                    g.drawRoundedRectangle (c.expanded (0.5f), 2.5f, 1.6f);
                    g.fillRect (c.getX(), c.getY() - 3.0f, c.getWidth(), 2.0f);
                }
            }
        }

        // right-click: Clear, Fill, Dice (a random pattern), Euclid (hits spread evenly over the Length)
        void menu()
        {
            juce::PopupMenu m;
            m.addItem (1, "Clear"); m.addItem (2, "Fill"); m.addItem (3, "Dice: a new random pattern");
            m.addSeparator();
            for (int k = 2; k <= 9; ++k) m.addItem (10 + k, "Euclid: " + juce::String (k) + " hits over the Length");
            m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
            m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<StepRow> (this)] (int r)
            {
                if (safe == nullptr || r == 0) return;
                auto& self = *safe;
                const int len = juce::jlimit (1, 16, pint (self.proc, patExtraParam (self.pat, 0)));
                int mask = 0;
                if (r == 2) mask = 0xffff;
                else if (r == 3)
                {
                    juce::Random rnd (juce::Time::currentTimeMillis());
                    for (int i = 0; i < len; ++i) if (rnd.nextFloat() < 0.4f) mask |= 1 << i;
                    if (mask == 0) mask = 1;
                }
                else if (r >= 12)
                {
                    const int k = juce::jmin (r - 10, len);
                    for (int i = 0; i < len; ++i) if ((i + 1) * k / len - i * k / len >= 1) mask |= 1 << i;
                }
                setParam (self.proc, patParam (self.pat, 0), (float) juce::jlimit (0, 65535, mask));
                self.repaint();
            });
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) { menu(); return; }
            const int i = stepAt (e.position);
            if (i < 0 || i >= curLen()) return;
            paintOn = ! bit (maskIdx (i));
            lastStep = i;
            setBit (maskIdx (i), paintOn);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            const int i = stepAt (e.position);
            if (i < 0 || i >= curLen() || i == lastStep) return;
            lastStep = i;
            if (bit (maskIdx (i)) != paintOn) setBit (maskIdx (i), paintOn);
        }
        void mouseUp (const juce::MouseEvent&) override { lastStep = -1; }

    private:
        void refreshVisibility()
        {
            const bool control = pint (proc, patParam (pat, 1)) == 4;
            if (tgt.isVisible() != control) { tgt.setVisible (control); depth.setVisible (control); }
        }
        double stepBeats() const
        {
            static const double b[6] = { 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0 };
            return b[juce::jlimit (0, 5, pint (proc, patParam (pat, 4)))];
        }
        Rf stepsArea() const { return Rf (386.0f, 6.0f, 250.0f, (float) getHeight() - 10.0f); }
        int stepAt (Pt p) const
        {
            const auto a = stepsArea();
            if (p.x < a.getX() || p.x >= a.getRight() || p.y < 0.0f || p.y > (float) getHeight()) return -1;
            return juce::jlimit (0, 15, (int) ((p.x - a.getX()) / a.getWidth() * 16.0f));
        }
        int curLen() const { return juce::jlimit (1, 16, pint (proc, patExtraParam (pat, 0))); }
        int maskIdx (int shown) const { const int n = curLen(); return ((shown + n) - (pint (proc, patExtraParam (pat, 1)) % n)) % n; }   // the shown step -> the stored one (Rotate)
        bool bit (int step) const { return ((pint (proc, patParam (pat, 0)) >> step) & 1) != 0; }
        void setBit (int step, bool v)
        {
            int m = pint (proc, patParam (pat, 0));
            if (v) m |= (1 << step); else m &= ~(1 << step);
            setParam (proc, patParam (pat, 0), (float) juce::jlimit (0, 65535, m));
            repaint();
        }

        ConfluxProcessor& proc;
        int pat;
        ChoiceBox drive, div;
        TargetBox tgt;
        Dial depth, lenD, rotD, chanceD;
        ChoiceBox shapeB;
        double beatPosition = 0.0;
        float phase = 0.0f;
        bool paintOn = true;
        int lastStep = -1;
    };

    class SigilsPanel : public PanelBase
    {
    public:
        explicit SigilsPanel (ConfluxProcessor& p) : PanelBase (p, 0x51611u)
        {
            for (int s = 0; s < kSigils; ++s)
            {
                cards[(size_t) s] = std::make_unique<SigilCard> (p, s);
                addAndMakeVisible (*cards[(size_t) s]);
                cards[(size_t) s]->setBounds ((s % 4) * (SigilCard::kCardW + 8), (s / 4) * (SigilCard::kCardH + 6), SigilCard::kCardW, SigilCard::kCardH);
            }
            for (int i = 0; i < 3; ++i)
            {
                rows[(size_t) i] = std::make_unique<StepRow> (p, i);
                addAndMakeVisible (*rows[(size_t) i]);
                rows[(size_t) i]->setBounds (0, 388 + i * 37, kW, 34);
            }
        }

        void paint (Graphics& g) override
        {
            paintBackdrop (g);
            g.setColour (L::kLine.withAlpha (0.7f));
            g.fillRect (0, 383, kW, 1);
        }

        void onTick() override
        {
            for (int s = 0; s < kSigils; ++s) cards[(size_t) s]->update (view.sig[s], haveView, t);
            for (auto& r : rows) r->setBeat (beatPos, view.beat);
        }

    private:
        std::array<std::unique_ptr<SigilCard>, kSigils> cards;
        std::array<std::unique_ptr<StepRow>, 3> rows;
    };

    //==========================================================================
    // PERFORM
    //==========================================================================

    // The X/Y pad: drag, glowing ripples, a fading trail of motes, a crosshair
    class PadView : public juce::Component
    {
    public:
        explicit PadView (ConfluxProcessor& p) : proc (p) { setMouseCursor (juce::MouseCursor::CrosshairCursor); }

        void update (float t, float beatGlow, float engineX, float engineY, bool haveData)
        {
            pulse = beatGlow;
            ex = haveData ? engineX : px(); ey = haveData ? engineY : py();
            // trail: one mote per tick at the thumb, fading
            const Pt p = thumb();
            const bool moving = std::abs (p.x - lastTrail.x) + std::abs (p.y - lastTrail.y) > 0.6f;
            lastTrail = p;
            if (moving || dragging || (trailTick++ % 4) == 0)
            {
                auto& m = trail[(size_t) trailHead];
                m.x = p.x + ((trailTick * 37) % 7 - 3) * 0.6f; m.y = p.y + ((trailTick * 53) % 7 - 3) * 0.6f; m.age = 0.0f; m.on = true;
                trailHead = (trailHead + 1) % kTrail;
            }
            for (auto& m : trail) if (m.on) { m.age += 1.0f / 30.0f; m.y -= 0.35f; if (m.age > 1.4f) m.on = false; }
            for (auto& r : ripples) if (r.on) { r.age += 1.0f / 30.0f; if (r.age > 1.2f) r.on = false; }
            if (dragging && ++rippleTick % 7 == 0) spawnRipple (p, 0.6f);
            juce::ignoreUnused (t);
        }

        void resized() override
        {
            grid.rebuild (getWidth(), getHeight(), [this] (Graphics& g) { paintGrid (g); });
        }

        void paint (Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const float tt = (float) nowSeconds();
            g.setColour (Colour (0xff07090c));
            g.fillRoundedRectangle (b, 5.0f);
            const Pt p = thumb();
            // the field brightens round the thumb
            glowAt (g, p, b.getWidth() * 0.55f, L::kTeal, 0.16f + 0.08f * pulse + (dragging ? 0.08f : 0.0f));
            glowAt (g, { b.getWidth() * (1.0f - px()), b.getHeight() * py() }, b.getWidth() * 0.35f, L::kViolet, 0.06f);
            grid.paint (g);
            // ripples
            for (const auto& r : ripples)
            {
                if (! r.on) continue;
                const float u = r.age / 1.2f, rad = 8.0f + 120.0f * (1.0f - (1.0f - u) * (1.0f - u));
                g.setColour (L::kGold.withAlpha ((1.0f - u) * 0.5f * r.strength));
                g.drawEllipse (r.x - rad, r.y - rad, rad * 2.0f, rad * 2.0f, 1.6f - u);
                g.setColour (L::kTeal.withAlpha ((1.0f - u) * 0.25f * r.strength));
                g.drawEllipse (r.x - rad * 0.7f, r.y - rad * 0.7f, rad * 1.4f, rad * 1.4f, 1.0f);
            }
            // the trail
            for (const auto& m : trail)
            {
                if (! m.on) continue;
                const float a = 1.0f - m.age / 1.4f;
                glowAt (g, { m.x, m.y }, 6.0f + 6.0f * a, L::kGoldHi, 0.22f * a);
                g.setColour (L::kGoldHi.withAlpha (0.7f * a * a));
                g.fillEllipse (m.x - 1.5f * a - 0.5f, m.y - 1.5f * a - 0.5f, 3.0f * a + 1.0f, 3.0f * a + 1.0f);
            }
            // crosshair
            g.setGradientFill (juce::ColourGradient (L::kGold.withAlpha (0.0f), 0.0f, p.y, L::kGold.withAlpha (0.55f), p.x, p.y, false));
            g.fillRect (0.0f, p.y - 0.5f, p.x, 1.0f);
            g.setGradientFill (juce::ColourGradient (L::kGold.withAlpha (0.55f), p.x, p.y, L::kGold.withAlpha (0.0f), b.getWidth(), p.y, false));
            g.fillRect (p.x, p.y - 0.5f, b.getWidth() - p.x, 1.0f);
            g.setGradientFill (juce::ColourGradient (L::kGold.withAlpha (0.0f), p.x, 0.0f, L::kGold.withAlpha (0.55f), p.x, p.y, false));
            g.fillRect (p.x - 0.5f, 0.0f, 1.0f, p.y);
            g.setGradientFill (juce::ColourGradient (L::kGold.withAlpha (0.55f), p.x, p.y, L::kGold.withAlpha (0.0f), p.x, b.getHeight(), false));
            g.fillRect (p.x - 0.5f, p.y, 1.0f, b.getHeight() - p.y);
            // where the engine has it (smoothed): a quiet ring
            const Pt e (ex * b.getWidth(), (1.0f - ey) * b.getHeight());
            g.setColour (L::kTeal.withAlpha (0.55f));
            g.drawEllipse (e.x - 14.0f, e.y - 14.0f, 28.0f, 28.0f, 1.0f);
            // the thumb
            const float rr = 10.0f * (1.0f + 0.16f * pulse) + (dragging ? 2.0f : 0.0f) + 0.8f * std::sin (tt * 4.0f);
            glowAt (g, p, rr * 3.0f, L::kGold, 0.55f);
            g.setGradientFill (juce::ColourGradient (L::kGoldHi, p.x - rr * 0.3f, p.y - rr * 0.4f, L::kGold.darker (0.6f), p.x + rr * 0.5f, p.y + rr * 0.6f, true));
            g.fillEllipse (p.x - rr, p.y - rr, rr * 2.0f, rr * 2.0f);
            g.setColour (L::kInk.withAlpha (0.9f));
            g.drawEllipse (p.x - rr, p.y - rr, rr * 2.0f, rr * 2.0f, 1.2f);
            // values
            g.setColour (L::kInk.withAlpha (0.9f));
            g.setFont (monoFont (11.0f));
            const bool right = p.x > b.getWidth() * 0.6f, low = p.y > b.getHeight() * 0.85f;
            g.drawText ("X " + juce::String (juce::roundToInt (px() * 100.0f)) + "   Y " + juce::String (juce::roundToInt (py() * 100.0f)),
                        Rf (p.x + (right ? -108.0f : 16.0f), p.y + (low ? -26.0f : 12.0f), 92.0f, 14.0f), right ? juce::Justification::centredRight : juce::Justification::centredLeft, false);
            g.setColour (L::kLine.interpolatedWith (L::kTeal, dragging ? 0.8f : 0.2f));
            g.drawRoundedRectangle (b.reduced (0.5f), 5.0f, 1.0f);
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            dragging = true;
            dragX.begin (proc, pPadX); dragY.begin (proc, pPadY);
            spawnRipple (e.position, 1.0f);
            moveTo (e.position);
        }
        void mouseDrag (const juce::MouseEvent& e) override { moveTo (e.position); }
        void mouseUp (const juce::MouseEvent&) override { dragging = false; dragX.end(); dragY.end(); }
        void mouseDoubleClick (const juce::MouseEvent&) override
        {
            dragX.end(); dragY.end();
            setParam (proc, pPadX, 50.0f); setParam (proc, pPadY, 50.0f);
            spawnRipple (thumb(), 1.0f);
        }

        float px() const { return clamp01 (pv (proc, pPadX) / 100.0f); }
        float py() const { return clamp01 (pv (proc, pPadY) / 100.0f); }

    private:
        static constexpr int kTrail = 44, kRipples = 6;
        struct Mote { float x = 0, y = 0, age = 0; bool on = false; };
        struct Ripple { float x = 0, y = 0, age = 0, strength = 1; bool on = false; };

        Pt thumb() const { return { px() * (float) getWidth(), (1.0f - py()) * (float) getHeight() }; }
        void moveTo (Pt p)
        {
            const float x = clamp01 (p.x / (float) getWidth()), y = clamp01 (1.0f - p.y / (float) getHeight());
            dragX.set (x * 100.0f); dragY.set (y * 100.0f);
            repaint();
        }
        void spawnRipple (Pt p, float strength)
        {
            auto& r = ripples[(size_t) rippleHead];
            r.x = p.x; r.y = p.y; r.age = 0.0f; r.strength = strength; r.on = true;
            rippleHead = (rippleHead + 1) % kRipples;
        }
        void paintGrid (Graphics& g) const
        {
            const float w = (float) getWidth(), h = (float) getHeight();
            for (int k = 1; k < 8; ++k)
            {
                g.setColour (Colour (0xff1d2a2c).withAlpha (k == 4 ? 0.95f : 0.5f));
                g.fillRect (w * (float) k / 8.0f - 0.5f, 0.0f, 1.0f, h);
                g.fillRect (0.0f, h * (float) k / 8.0f - 0.5f, w, 1.0f);
            }
            g.setColour (L::kDim.withAlpha (0.7f));
            g.setFont (titleFont (9.0f, 0.2f));
            g.drawText ("X", Rf (w - 20.0f, h - 18.0f, 14.0f, 12.0f), juce::Justification::centredRight, false);
            g.drawText ("Y", Rf (6.0f, 6.0f, 14.0f, 12.0f), juce::Justification::centredLeft, false);
        }

        ConfluxProcessor& proc;
        Layer grid;
        Mote trail[kTrail];
        Ripple ripples[kRipples];
        int trailHead = 0, rippleHead = 0, trailTick = 0, rippleTick = 0;
        bool dragging = false;
        Drag dragX, dragY;
        Pt lastTrail;
        float pulse = 0.0f, ex = 0.5f, ey = 0.5f;
    };

    // one macro: the orb with its two targets
    struct MacroColumn
    {
        std::unique_ptr<Dial> orb, d1, d2;
        std::unique_ptr<TargetBox> t1, t2;
    };

    class PerformPanel : public PanelBase
    {
    public:
        explicit PerformPanel (ConfluxProcessor& p) : PanelBase (p, 0x9e4f021u), pad (p)
        {
            const Colour mc[kMacros] = { L::kGold, L::kTeal, L::kVioletHi, kBlue() };
            constexpr int colW = 102, gap = 6;
            for (int m = 0; m < kMacros; ++m)
            {
                auto& c = macros[(size_t) m];
                const int x = m * (colW + gap);
                c.orb = std::make_unique<Dial> (p, macroParam (m), kMacroNames[m], mc[m], Dial::big);
                c.orb->setBounds (x, 20, colW, 140);
                c.t1 = std::make_unique<TargetBox> (p, macroTargetParam (m, 0), mc[m]);
                c.t2 = std::make_unique<TargetBox> (p, macroTargetParam (m, 1), mc[m]);
                c.d1 = std::make_unique<Dial> (p, macroDepthParam (m, 0), "", mc[m], Dial::mini);
                c.d2 = std::make_unique<Dial> (p, macroDepthParam (m, 1), "", mc[m], Dial::mini);
                c.t1->setBounds (x, 168, colW, 20);
                c.d1->setBounds (x + 12, 190, 80, 24);
                c.t2->setBounds (x, 218, colW, 20);
                c.d2->setBounds (x + 12, 240, 80, 24);
                for (Component* k : { (Component*) c.orb.get(), (Component*) c.t1.get(), (Component*) c.t2.get(), (Component*) c.d1.get(), (Component*) c.d2.get() }) addAndMakeVisible (k);
            }
            for (int j = 0; j < kPadDest; ++j)
            {
                dest[(size_t) j].t = std::make_unique<TargetBox> (p, padTargetParam (j), L::kTeal);
                dest[(size_t) j].axis = std::make_unique<ChoiceBox> (p, padAxisParam (j), L::kTeal);
                dest[(size_t) j].d = std::make_unique<Dial> (p, padDepthParam (j), "", L::kTeal, Dial::mini);
                const int y = 304 + j * 34;
                dest[(size_t) j].t->setBounds (22, y, 204, 22);
                dest[(size_t) j].axis->setBounds (232, y, 64, 22);
                dest[(size_t) j].d->setBounds (306, y - 1, 90, 24);
                addAndMakeVisible (*dest[(size_t) j].t); addAndMakeVisible (*dest[(size_t) j].axis); addAndMakeVisible (*dest[(size_t) j].d);
            }
            addAndMakeVisible (pad);
            pad.setBounds (450, 22, 390, 390);
        }

        void paint (Graphics& g) override
        {
            paintBackdrop (g);
            sectionTitle (g, "Macros", 0, 2, 200, L::kGold);
            sectionTitle (g, "Pad destinations", 0, 276, 240, L::kTeal);
            sectionTitle (g, "The pad", 450, 2, 200, L::kTeal);
            g.setColour (L::kLine.withAlpha (0.7f));
            g.fillRect (0, 272, 424, 1);
            g.fillRect (432, 0, 1, kH);
            g.setColour (L::kDim);
            g.setFont (titleFont (8.5f, 0.16f));
            g.drawText ("AXIS", 232, 292, 64, 12, juce::Justification::centred, false);
            g.drawText ("DEPTH", 306, 292, 90, 12, juce::Justification::centred, false);
            // numbered destination lamps, brightened by how far the pad drives them
            for (int j = 0; j < kPadDest; ++j)
            {
                const int y = 304 + j * 34;
                const float act = destActivity (j);
                const Pt c (10.0f, (float) y + 11.0f);
                glowAt (g, c, 11.0f, L::kTeal, 0.1f + 0.7f * act);
                g.setColour (L::kTeal.withAlpha (0.4f + 0.6f * act));
                g.setFont (monoFont (10.0f));
                g.drawText (juce::String (j + 1), Rf (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f), juce::Justification::centred, false);
            }
            g.setColour (L::kDim);
            g.setFont (monoFont (10.0f));
            g.drawText ("drag to play  /  double-click to centre", 450, 418, 390, 14, juce::Justification::centred, false);
            g.setColour (L::kInk.withAlpha (0.85f));
            g.setFont (monoFont (13.0f));
            g.drawText ("X " + juce::String (juce::roundToInt (pad.px() * 100.0f)) + "    Y " + juce::String (juce::roundToInt (pad.py() * 100.0f)), 450, 440, 390, 18, juce::Justification::centred, false);
        }

        void onTick() override
        {
            for (int m = 0; m < kMacros; ++m)
            {
                auto& c = macros[(size_t) m];
                c.orb->engine = haveView ? clamp01 (view.macro[m]) : -1.0f;
                const bool any = pint (proc, macroTargetParam (m, 0)) > 0 || pint (proc, macroTargetParam (m, 1)) > 0;
                c.orb->lit = any ? pnorm (proc, macroParam (m)) * (0.75f + 0.25f * beatPulse()) : 0.0f;
                c.d1->lit = pint (proc, macroTargetParam (m, 0)) > 0 ? pnorm (proc, macroParam (m)) : 0.0f;
                c.d2->lit = pint (proc, macroTargetParam (m, 1)) > 0 ? pnorm (proc, macroParam (m)) : 0.0f;
            }
            for (int j = 0; j < kPadDest; ++j) dest[(size_t) j].d->lit = destActivity (j);
            pad.update (t, beatPulse(), view.padX, view.padY, haveView);
        }

    private:
        // how far the pad pushes destination j (0..1)
        float destActivity (int j) const
        {
            if (pint (proc, padTargetParam (j)) <= 0) return 0.0f;
            const int ax = pint (proc, padAxisParam (j));
            const float x = pad.px(), y = pad.py();
            return ax == 0 ? x : (ax == 1 ? y : 0.5f * (x + y));
        }

        struct Dest { std::unique_ptr<TargetBox> t; std::unique_ptr<ChoiceBox> axis; std::unique_ptr<Dial> d; };
        PadView pad;
        std::array<MacroColumn, kMacros> macros;
        std::array<Dest, kPadDest> dest;
    };

    //==========================================================================
    // GRIMOIRE
    //==========================================================================
    inline Colour categoryColour (const juce::String& cat)
    {
        if (cat == "Ruin")   return kRed();
        if (cat == "Choir")  return L::kVioletHi;
        if (cat == "Space")  return L::kTeal;
        if (cat == "Motion") return L::kGold;
        if (cat == "Quiet")  return kBlue();
        if (cat == "User")   return Colour (0xffd9d2c0);
        static const Colour more[6] = { Colour (0xffd98a5f), Colour (0xff8ccf7e), Colour (0xffe07ab0), Colour (0xff5fd0d9), Colour (0xffb0a05a), Colour (0xff9a8ae0) };
        return more[hashString (cat) % 6u];
    }

    // a chip that filters the list: its category's colour, glowing while chosen
    class CatChip : public juce::Button
    {
    public:
        CatChip (const juce::String& text, Colour c) : juce::Button (text), col (c) {}

        void paintButton (Graphics& g, bool over, bool down) override
        {
            const auto b = getLocalBounds().toFloat().reduced (1.0f);
            const bool on = getToggleState();
            const float tt = (float) nowSeconds();
            g.setColour (on ? col.withAlpha (0.2f) : (down ? col.withAlpha (0.12f) : L::kBg.withAlpha (0.9f)));
            g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
            if (on) glowAt (g, b.getCentre(), b.getWidth() * 0.6f, col, 0.14f + 0.05f * std::sin (tt * 2.5f));
            g.setColour (on || over ? col : L::kLine);
            g.drawRoundedRectangle (b, b.getHeight() * 0.5f, on ? 1.6f : 1.0f);
            const Pt d (b.getX() + 11.0f, b.getCentreY());
            g.setColour (on || over ? col : col.withAlpha (0.45f));
            g.fillEllipse (d.x - 2.5f, d.y - 2.5f, 5.0f, 5.0f);
            g.setColour (on || over ? L::kInk : L::kDim);
            g.setFont (titleFont (9.5f, 0.14f));
            g.drawText (getButtonText().toUpperCase(), b.withTrimmedLeft (20.0f), juce::Justification::centredLeft, false);
        }

    private:
        Colour col;
    };

    // The Grimoire: every Manifestation categories and favourites (stars), each with its own little
    // living glyph. Favourites are kept in a small text file in the user's application data folder.
    class GrimoirePanel : public PanelBase, private juce::ListBoxModel
    {
    public:
        explicit GrimoirePanel (ConfluxProcessor& p) : PanelBase (p, 0x62170u), saveButton ("SAVE")
        {
            loadFavourites();
            proc.refreshUserPresets();
            // (no search box: the categories and favourites are enough)
            search.setTextToShowWhenEmpty ("Search the Grimoire", L::kDim);
            search.setColour (juce::TextEditor::backgroundColourId, Colour (0xff0b1114));
            search.setColour (juce::TextEditor::textColourId, L::kInk);
            search.setColour (juce::TextEditor::outlineColourId, L::kLine);
            search.setColour (juce::TextEditor::focusedOutlineColourId, L::kGold);
            search.setColour (juce::TextEditor::highlightColourId, L::kGold.withAlpha (0.3f));
            search.setFont (titleFont (13.0f, 0.04f));
            search.onTextChange = [this] { refilter(); };
            addAndMakeVisible (list);
            list.setModel (this);
            list.setRowHeight (kRowH);
            list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
            list.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
            list.addMouseListener (this, true);

            names.add ("All"); names.add ("Starred");
            for (int i = 0; i < kNumCategories; ++i) names.add (kCategoryNames[i]);
            names.add ("User");
            for (int i = 0; i < names.size(); ++i)
            {
                chips.push_back (std::make_unique<CatChip> (names[i], i == 0 ? L::kGoldHi : (i == 1 ? L::kGold : categoryColour (names[i]))));
                chips.back()->onClick = [this, i] { category = i; refresh(); };
                addAndMakeVisible (*chips.back());
            }
            addAndMakeVisible (saveButton);
            saveButton.setTooltip ("Keep the current settings as your own Manifestation.");
            saveButton.onClick = [this] { promptSave(); };

            search.setBounds (0, 0, 0, 0);
            saveButton.setBounds (526, 0, 90, 28);
            int x = 0;
            for (auto& c : chips) { const int w = 86; c->setBounds (x, 38, w, 24); x += w + 6; }
            list.setBounds (0, 72, kW, kH - 72);
            refresh();
        }

        ~GrimoirePanel() override { list.setModel (nullptr); }

        void paint (Graphics& g) override
        {
            paintBackdrop (g);
            g.setColour (L::kGold);
            g.setFont (titleFont (16.0f, 0.3f));
            g.drawText ("THE GRIMOIRE", 0, 0, 180, 28, juce::Justification::centredLeft, false);
            g.setColour (L::kDim);
            g.setFont (monoFont (10.0f));
            g.drawText (juce::String ((int) shown.size()) + " MANIFESTATIONS", kW - 220, 0, 220, 28, juce::Justification::centredRight, false);
            g.setColour (L::kLine.withAlpha (0.7f));
            g.fillRect (0, 67, kW, 1);
            if (shown.empty())
            {
                g.setColour (L::kDim);
                g.setFont (titleFont (13.0f, 0.1f));
                g.drawText (category == 1 ? "NO STARS YET: CLICK A STAR TO KEEP A MANIFESTATION HERE" : "NOTHING IN THE GRIMOIRE MATCHES", 0, 200, kW, 24, juce::Justification::centred, false);
            }
        }

        void onTick() override
        {
            // user presets can appear (saved elsewhere) or the list can grow: refilter when the count changes
            if (proc.numPresets() != knownCount) { knownCount = proc.numPresets(); refilter(); }
            if (proc.getPresetIndex() != knownCurrent) { knownCurrent = proc.getPresetIndex(); loadFlash = 1.0f; }
            loadFlash = juce::jmax (0.0f, loadFlash - 0.04f);
            list.repaint();
        }

        void mouseMove (const juce::MouseEvent& e) override
        {
            const auto p = e.getEventRelativeTo (&list).getPosition();
            hoverRow = list.getRowContainingPosition (p.x, p.y);
        }
        void mouseExit (const juce::MouseEvent& e) override
        {
            if (! list.getLocalBounds().contains (e.getEventRelativeTo (&list).getPosition())) hoverRow = -1;
        }

    private:
        static constexpr int kRowH = 40;

        void refresh()
        {
            for (size_t i = 0; i < chips.size(); ++i) chips[i]->setToggleState ((int) i == category, juce::dontSendNotification);
            refilter();
        }

        juce::String categoryOf (int index) const
        {
            if (proc.isUserPreset (index)) return "User";
            constexpr int known = (int) (sizeof (kCategories) / sizeof (kCategories[0]));
            return juce::isPositiveAndBelow (index, known) ? juce::String (kCategories[index]) : juce::String();
        }

        void refilter()
        {
            shown.clear();
            const auto q = search.getText().trim().toLowerCase();
            for (int i = 0; i < proc.numPresets(); ++i)
            {
                const auto name = proc.presetName (i);
                const auto cat = categoryOf (i);
                if (category == 1 && ! favourites.contains (name)) continue;
                if (category >= 2 && cat != names[category]) continue;
                if (q.isNotEmpty() && ! (name.toLowerCase().contains (q) || cat.toLowerCase().contains (q))) continue;
                shown.push_back (i);
            }
            knownCount = proc.numPresets();
            list.updateContent();
            list.repaint();
            repaint();
        }

        int getNumRows() override { return (int) shown.size(); }

        void paintListBoxItem (int row, Graphics& g, int w, int h, bool) override
        {
            if (row < 0 || row >= (int) shown.size()) return;
            const int idx = shown[(size_t) row];
            const bool current = idx == proc.getPresetIndex();
            const bool hover = row == hoverRow;
            const auto name = proc.presetName (idx);
            const auto cat = categoryOf (idx);
            const Colour cc = cat.isNotEmpty() ? categoryColour (cat) : L::kDim;
            const float tt = (float) nowSeconds();
            const float hf = (float) h;
            const float flash = current ? loadFlash : 0.0f;

            if (current)
            {
                g.setGradientFill (juce::ColourGradient (L::kGold.withAlpha (0.18f + 0.10f * flash), 0.0f, 0.0f, L::kGold.withAlpha (0.02f), (float) w, 0.0f, false));
                g.fillRect (0, 0, w, h - 1);
                g.setColour (L::kGold);
                g.fillRect (0, 2, 3, h - 5);
                glowAt (g, { 56.0f, hf * 0.5f }, 34.0f, L::kGold, 0.20f + 0.08f * std::sin (tt * 2.2f) + 0.3f * flash);
            }
            else if (hover)
            {
                g.setColour (Colour (0x0affffff));
                g.fillRect (0, 0, w, h - 1);
                glowAt (g, { 56.0f, hf * 0.5f }, 26.0f, cc, 0.12f);
            }
            g.setColour (L::kLine.withAlpha (0.55f));
            g.fillRect (0, h - 1, w, 1);

            // the star
            const bool fav = favourites.contains (name);
            const Pt sc (20.0f, hf * 0.5f);
            if (fav) glowAt (g, sc, 12.0f, L::kGold, 0.35f);
            starPath.clear();
            starPath.addStar (sc, 5, 3.8f, 8.2f);
            g.setColour (fav ? L::kGold : (hover ? L::kDim : L::kLine));
            if (fav) g.fillPath (starPath); else g.strokePath (starPath, juce::PathStrokeType (1.0f));

            // the glyph, turning gently (faster when it is the current one or under the mouse)
            const float speed = current ? 0.55f : (hover ? 0.4f : 0.12f);
            const float rot = tt * speed * (((hashString (name) >> 3) & 1u) != 0 ? 1.0f : -1.0f) + (float) (hashString (name) & 255u) * 0.02f;
            drawSeedGlyph (g, hashString (name), { 56.0f, hf * 0.5f }, 12.5f, current ? L::kGoldHi : cc, current ? 1.0f : (hover ? 0.95f : 0.7f), rot);

            // the name
            g.setColour (current ? L::kGoldHi : (hover ? L::kInk : L::kInk.withAlpha (0.9f)));
            g.setFont (titleFont (14.0f, 0.08f));
            g.drawText (name.toUpperCase(), 84, 0, w - 84 - 150, h, juce::Justification::centredLeft, false);

            // the category chip
            if (cat.isNotEmpty())
            {
                const Rf chip ((float) w - 118.0f, hf * 0.5f - 9.0f, 100.0f, 18.0f);
                g.setColour (cc.withAlpha (hover || current ? 0.24f : 0.14f));
                g.fillRoundedRectangle (chip, 9.0f);
                g.setColour (cc.withAlpha (0.8f));
                g.drawRoundedRectangle (chip, 9.0f, 1.0f);
                g.setColour (cc.brighter (0.3f));
                g.setFont (monoFont (9.5f));
                g.drawText (cat.toUpperCase(), chip, juce::Justification::centred, false);
            }
            if (current && proc.presetIsEdited())
            {
                g.setColour (L::kDim);
                g.setFont (monoFont (9.0f));
                g.drawText ("EDITED", w - 190, 0, 64, h, juce::Justification::centredRight, false);
            }
        }

        void listBoxItemClicked (int row, const juce::MouseEvent& e) override
        {
            if (row < 0 || row >= (int) shown.size()) return;
            const int idx = shown[(size_t) row];
            const auto name = proc.presetName (idx);
            if (e.mods.isPopupMenu())
            {
                if (! proc.isUserPreset (idx)) return;
                juce::PopupMenu m;
                m.addItem (1, "Delete \"" + name + "\"");
                m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&list), [this, idx] (int r)
                {
                    if (r == 1) { proc.deleteUserPreset (idx); refilter(); }
                });
                return;
            }
            if (e.x < 38)
            {
                if (favourites.contains (name)) favourites.removeString (name); else favourites.add (name);
                saveFavourites();
                if (category == 1) refilter(); else list.repaint();
                return;
            }
            proc.applyPreset (idx);
            loadFlash = 1.0f;
            knownCurrent = proc.getPresetIndex();
            list.repaint();
        }

        void promptSave()
        {
            const int cur = proc.getPresetIndex();
            const juce::String base = juce::isPositiveAndBelow (cur, proc.numPresets()) ? proc.presetName (cur) : juce::String ("Manifestation");
            auto* w = new juce::AlertWindow ("Save to the Grimoire", "Name your Manifestation.", juce::MessageBoxIconType::NoIcon, this);
            w->addTextEditor ("name", "My " + base);
            w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<GrimoirePanel> (this), w] (int res)
            {
                if (safe == nullptr || res != 1) return;
                const auto name = w->getTextEditorContents ("name").trim();
                if (name.isNotEmpty() && safe->proc.saveUserPreset (name))
                {
                    safe->category = 0;
                    safe->refresh();
                }
            }), true);
        }

        static juce::File favouritesFile()
        {
            return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Audio Summoner").getChildFile ("Conflux-favourites.txt");
        }
        void loadFavourites()
        {
            favourites.clear();
            const auto f = favouritesFile();
            if (f.existsAsFile()) favourites.addLines (f.loadFileAsString());
            favourites.removeEmptyStrings();
        }
        void saveFavourites() const
        {
            const auto f = favouritesFile();
            if (f.getParentDirectory().createDirectory().wasOk()) f.replaceWithText (favourites.joinIntoString ("\n"));
        }

        juce::TextEditor search;
        juce::ListBox list { "grimoire", nullptr };
        std::vector<std::unique_ptr<CatChip>> chips;
        sk::rite::RiteButton saveButton;
        juce::StringArray names, favourites;
        std::vector<int> shown;
        juce::Path starPath;
        int category = 0, hoverRow = -1, knownCount = -1, knownCurrent = -2;
        float loadFlash = 0.0f;
    };

    //==========================================================================
    // MASTER
    //==========================================================================

    // the 3-band EQ: a glowing response curve over the live 8-band input spectrum; drag the three handles
    class EqView : public juce::Component
    {
    public:
        static constexpr float kMinHz = 20.0f, kMaxHz = 20000.0f, kRange = 15.0f, kLowHz = 120.0f, kHighHz = 6000.0f;

        explicit EqView (ConfluxProcessor& p) : proc (p) {}

        void update (const float* bands, bool haveData, float t)
        {
            for (int i = 0; i < 8; ++i)
            {
                float v = bands[i];
                if (! haveData) v = 0.35f + 0.25f * std::sin (t * (1.1f + 0.3f * (float) i) + (float) i * 1.3f) * (1.0f - (float) i * 0.07f);
                spec[i] = juce::jmax (clamp01 (v), spec[i] * 0.86f);
                peak[i] = juce::jmax (spec[i], peak[i] - 0.012f);
            }
        }

        void resized() override
        {
            grid.rebuild (getWidth(), getHeight(), [this] (Graphics& g) { paintGrid (g); });
        }

        void paint (Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const float w = b.getWidth(), h = b.getHeight(), tt = (float) nowSeconds();
            g.setColour (Colour (0xff07090c));
            g.fillRoundedRectangle (b, 5.0f);
            grid.paint (g);

            // the live spectrum, behind: eight bars across the log axis
            for (int i = 0; i < 8; ++i)
            {
                const float f0 = kMinHz * std::pow (kMaxHz / kMinHz, (float) i / 8.0f), f1 = kMinHz * std::pow (kMaxHz / kMinHz, (float) (i + 1) / 8.0f);
                const float x0 = xOf (f0) + 3.0f, x1 = xOf (f1) - 3.0f, bh = spec[i] * h * 0.78f;
                const Rf bar (x0, h - bh - 18.0f, x1 - x0, bh);
                g.setGradientFill (juce::ColourGradient (L::kTeal.withAlpha (0.34f), 0.0f, bar.getY(), L::kViolet.withAlpha (0.04f), 0.0f, h - 18.0f, false));
                g.fillRoundedRectangle (bar, 3.0f);
                g.setColour (L::kTeal.brighter (0.5f).withAlpha (0.55f));
                g.fillRect (bar.getX() + 2.0f, bar.getY(), bar.getWidth() - 4.0f, 1.5f);
                g.setColour (L::kGoldHi.withAlpha (0.4f));
                g.fillRect (bar.getX() + 4.0f, h - peak[i] * h * 0.78f - 18.0f, bar.getWidth() - 8.0f, 1.0f);
            }

            // the response
            const float gl = pv (proc, pMasLow), gm = pv (proc, pMasMid), gh = pv (proc, pMasHigh), fm = pv (proc, pMasMidFreq);
            const float zeroY = yOf (0.0f);
            const int n = 140;
            curve.clear();
            for (int i = 0; i <= n; ++i)
            {
                const float f = kMinHz * std::pow (kMaxHz / kMinHz, (float) i / (float) n);
                const float x = (float) i / (float) n * w, y = yOf (response (f, gl, gm, gh, fm));
                if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
            }
            area = curve;
            area.lineTo (w, zeroY); area.lineTo (0.0f, zeroY); area.closeSubPath();
            juce::ColourGradient fill (L::kTeal.withAlpha (0.30f), 0.0f, 0.0f, L::kTeal.withAlpha (0.30f), 0.0f, h, false);
            fill.addColour ((double) (zeroY / h), L::kTeal.withAlpha (0.04f));
            g.setGradientFill (fill);
            g.fillPath (area);
            g.setColour (L::kTeal.withAlpha (0.20f));
            g.strokePath (curve, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (L::kTeal.withAlpha (0.35f));
            g.strokePath (curve, juce::PathStrokeType (3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setGradientFill (juce::ColourGradient (L::kTeal.brighter (0.4f), 0.0f, 0.0f, L::kGoldHi, w, 0.0f, false));
            g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            // the handles
            const Pt hp[3] = { handle (0), handle (1), handle (2) };
            const Colour hc[3] = { L::kTeal, L::kGoldHi, L::kVioletHi };
            for (int k = 0; k < 3; ++k)
            {
                const bool hot = k == hover || k == dragHandle;
                const float r = hot ? 7.5f : 5.5f;
                glowAt (g, hp[k], hot ? 24.0f : 15.0f, hc[k], hot ? 0.7f : 0.38f + 0.08f * std::sin (tt * 2.0f + (float) k));
                g.setColour (L::kBg);
                g.fillEllipse (hp[k].x - r, hp[k].y - r, r * 2.0f, r * 2.0f);
                g.setColour (hc[k]);
                g.drawEllipse (hp[k].x - r, hp[k].y - r, r * 2.0f, r * 2.0f, 2.0f);
                g.fillEllipse (hp[k].x - 2.0f, hp[k].y - 2.0f, 4.0f, 4.0f);
                if (hot)
                {
                    const float v = k == 0 ? gl : (k == 1 ? gm : gh);
                    juce::String txt = juce::String (v, 1) + " dB";
                    if (k == 1) txt = juce::String (juce::roundToInt (fm)) + " Hz   " + txt;
                    const bool above = hp[k].y > 40.0f;
                    g.setColour (L::kInk);
                    g.setFont (monoFont (10.5f));
                    g.drawText (txt, Rf (hp[k].x - 60.0f, hp[k].y + (above ? -30.0f : 12.0f), 120.0f, 14.0f), juce::Justification::centred, false);
                }
            }
            g.setColour (L::kLine.interpolatedWith (L::kTeal, dragHandle >= 0 ? 0.8f : 0.2f));
            g.drawRoundedRectangle (b.reduced (0.5f), 5.0f, 1.0f);
        }

        void mouseMove (const juce::MouseEvent& e) override
        {
            const int h = handleAt (e.position);
            if (h != hover) { hover = h; repaint(); }
        }
        void mouseExit (const juce::MouseEvent&) override { if (hover != -1) { hover = -1; repaint(); } }
        void mouseDown (const juce::MouseEvent& e) override
        {
            dragHandle = handleAt (e.position);
            if (dragHandle < 0) return;
            dragGain.begin (proc, dragHandle == 0 ? pMasLow : (dragHandle == 1 ? pMasMid : pMasHigh));
            if (dragHandle == 1) dragFreq.begin (proc, pMasMidFreq);
            dragTo (e.position);
        }
        void mouseDrag (const juce::MouseEvent& e) override { if (dragHandle >= 0) dragTo (e.position); }
        void mouseUp (const juce::MouseEvent&) override { dragGain.end(); dragFreq.end(); dragHandle = -1; repaint(); }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            const int k = handleAt (e.position);
            if (k < 0) return;
            dragGain.end(); dragFreq.end();
            setParam (proc, k == 0 ? pMasLow : (k == 1 ? pMasMid : pMasHigh), 0.0f);
            if (k == 1) setParam (proc, pMasMidFreq, 1000.0f);
        }

        // the response of the three bands in dB (a display model: a smooth low shelf, a bell, a smooth high shelf)
        static float response (float f, float gl, float gm, float gh, float fm)
        {
            const float r1 = f / kLowHz, r2 = kHighHz / f;
            const float low = gl / (1.0f + r1 * r1);
            const float high = gh / (1.0f + r2 * r2);
            const float o = std::log2 (f / juce::jmax (1.0f, fm)) * 1.15f;
            const float mid = gm * std::exp (-o * o);
            return low + mid + high;
        }

    private:
        float xOf (float hz) const { return std::log (hz / kMinHz) / std::log (kMaxHz / kMinHz) * (float) getWidth(); }
        float hzOf (float x) const { return kMinHz * std::pow (kMaxHz / kMinHz, juce::jlimit (0.0f, 1.0f, x / (float) getWidth())); }
        float yOf (float db) const { return (float) (getHeight() - 18) * 0.5f - db / kRange * (float) (getHeight() - 18) * 0.5f + 0.0f; }
        float dbOfY (float y) const { return ((float) (getHeight() - 18) * 0.5f - y) / ((float) (getHeight() - 18) * 0.5f) * kRange; }
        Pt handle (int k) const
        {
            if (k == 0) return { xOf (kLowHz), yOf (pv (proc, pMasLow)) };
            if (k == 1) return { xOf (pv (proc, pMasMidFreq)), yOf (pv (proc, pMasMid)) };
            return { xOf (kHighHz), yOf (pv (proc, pMasHigh)) };
        }
        int handleAt (Pt p) const
        {
            int best = -1; float bd = 18.0f;
            for (int k = 0; k < 3; ++k)
            {
                const float d = handle (k).getDistanceFrom (p);
                if (d < bd) { bd = d; best = k; }
            }
            return best;
        }
        void dragTo (Pt p)
        {
            dragGain.set (juce::jlimit (-12.0f, 12.0f, dbOfY (p.y)));
            if (dragHandle == 1) dragFreq.set (hzOf (p.x));
            repaint();
        }
        void paintGrid (Graphics& g) const
        {
            const float w = (float) getWidth(), h = (float) getHeight();
            g.setFont (monoFont (9.0f));
            for (float db = -12.0f; db <= 12.01f; db += 6.0f)
            {
                const float y = yOf (db);
                g.setColour (db == 0.0f ? Colour (0xff2c3d3e) : Colour (0xff1a2527));
                g.fillRect (0.0f, y - 0.5f, w, 1.0f);
                g.setColour (L::kDim.withAlpha (0.8f));
                g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), Rf (4.0f, y - 12.0f, 30.0f, 11.0f), juce::Justification::centredLeft, false);
            }
            const float marks[] = { 30, 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
            for (float f : marks)
            {
                const bool major = f == 100 || f == 1000 || f == 10000;
                g.setColour (Colour (0xff1a2527).withAlpha (major ? 1.0f : 0.5f));
                g.fillRect (xOf (f) - 0.5f, 0.0f, 1.0f, h - 18.0f);
                if (major)
                {
                    g.setColour (L::kDim.withAlpha (0.85f));
                    g.drawText (f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f), Rf (xOf (f) - 20.0f, h - 16.0f, 40.0f, 12.0f), juce::Justification::centred, false);
                }
            }
            g.setColour (L::kDim.withAlpha (0.6f));
            g.setFont (titleFont (8.5f, 0.2f));
            g.drawText ("LOW", Rf (xOf (kLowHz) - 20.0f, 4.0f, 40.0f, 12.0f), juce::Justification::centred, false);
            g.drawText ("HIGH", Rf (xOf (kHighHz) - 20.0f, 4.0f, 40.0f, 12.0f), juce::Justification::centred, false);
        }

        ConfluxProcessor& proc;
        Layer grid;
        float spec[8] {}, peak[8] {};
        juce::Path curve, area;
        int hover = -1, dragHandle = -1;
        Drag dragGain, dragFreq;
    };

    // the output meters: two glowing bars with a scale between them and a falling peak mark
    class MeterPair : public juce::Component
    {
    public:
        void update (float l, float r, bool haveData, float t)
        {
            if (! haveData) { l = 0.35f + 0.2f * std::sin (t * 3.1f); r = 0.35f + 0.2f * std::sin (t * 2.7f + 1.0f); }
            const float tgt[2] = { l, r };
            for (int c = 0; c < 2; ++c)
            {
                const float db = 20.0f * std::log10 (juce::jmax (1.0e-4f, tgt[c]));
                const float f = clamp01 ((db + 48.0f) / 48.0f);
                level[c] = f > level[c] ? f : level[c] * 0.82f + f * 0.18f;
                if (f >= peak[c]) { peak[c] = f; hold[c] = 24; }
                else if (hold[c] > 0) --hold[c];
                else peak[c] = juce::jmax (f, peak[c] - 0.02f);
                clip[c] = tgt[c] >= 0.995f ? 30 : juce::jmax (0, clip[c] - 1);
            }
        }

        void resized() override
        {
            scale.rebuild (getWidth(), getHeight(), [this] (Graphics& g) { paintScale (g); });
        }

        void paint (Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setColour (Colour (0xff07090c));
            g.fillRoundedRectangle (b, 5.0f);
            scale.paint (g);
            const float tt = (float) nowSeconds();
            for (int c = 0; c < 2; ++c)
            {
                const auto r = barRect (c);
                g.setColour (Colour (0xff0e1518));
                g.fillRoundedRectangle (r, 3.0f);
                const float hh = r.getHeight() * level[c];
                const Rf fillR (r.getX(), r.getBottom() - hh, r.getWidth(), hh);
                juce::ColourGradient grad (kRed(), 0.0f, r.getY(), L::kTeal, 0.0f, r.getBottom(), false);
                grad.addColour (0.12, L::kGold);
                grad.addColour (0.35, L::kGold.interpolatedWith (L::kTeal, 0.5f));
                g.setGradientFill (grad);
                g.fillRoundedRectangle (fillR, 3.0f);
                glowAt (g, { r.getCentreX(), fillR.getY() }, 30.0f, level[c] > 0.88f ? kRed() : L::kTeal, 0.18f + 0.3f * level[c]);
                // LED segments cut across the bar
                g.setColour (Colour (0xff07090c));
                for (float y = r.getY() + 5.0f; y < r.getBottom(); y += 5.0f) g.fillRect (r.getX(), y, r.getWidth(), 1.5f);
                const float py = r.getBottom() - r.getHeight() * peak[c];
                g.setColour (L::kGoldHi.withAlpha (0.9f));
                g.fillRect (r.getX() - 2.0f, py - 1.0f, r.getWidth() + 4.0f, 2.0f);
                g.setColour (L::kLine.interpolatedWith (L::kTeal, 0.3f));
                g.drawRoundedRectangle (r, 3.0f, 1.0f);
                // clip lamp
                const Pt cl (r.getCentreX(), 14.0f);
                if (clip[c] > 0) glowAt (g, cl, 14.0f, kRed(), 0.8f);
                g.setColour (clip[c] > 0 ? kRed() : L::kLine);
                g.fillEllipse (cl.x - 3.0f, cl.y - 3.0f, 6.0f, 6.0f);
                g.setColour (L::kDim);
                g.setFont (titleFont (10.0f, 0.2f));
                g.drawText (c == 0 ? "L" : "R", Rf (r.getX(), b.getBottom() - 22.0f, r.getWidth(), 14.0f), juce::Justification::centred, false);
            }
            juce::ignoreUnused (tt);
        }

    private:
        Rf barRect (int c) const
        {
            const float w = (float) getWidth();
            return Rf (c == 0 ? w * 0.5f - 74.0f : w * 0.5f + 40.0f, 28.0f, 34.0f, (float) getHeight() - 28.0f - 28.0f);
        }
        void paintScale (Graphics& g) const
        {
            const auto r = barRect (0);
            g.setFont (monoFont (9.0f));
            const int dbs[] = { 0, -6, -12, -18, -24, -36, -48 };
            for (int d : dbs)
            {
                const float y = r.getBottom() - r.getHeight() * clamp01 (((float) d + 48.0f) / 48.0f);
                g.setColour (L::kDim.withAlpha (0.8f));
                g.drawText (juce::String (d), Rf (r.getRight() + 2.0f, y - 6.0f, 40.0f, 12.0f), juce::Justification::centred, false);
                g.setColour (L::kLine);
                g.fillRect (r.getRight() + 3.0f, y - 0.5f, 6.0f, 1.0f);
                g.fillRect (barRect (1).getX() - 9.0f, y - 0.5f, 6.0f, 1.0f);
            }
            g.setColour (L::kDim);
            g.setFont (titleFont (9.0f, 0.24f));
            g.drawText ("OUTPUT", Rf (0.0f, (float) getHeight() - 18.0f, (float) getWidth(), 14.0f), juce::Justification::centred, false);
        }

        Layer scale;
        float level[2] {}, peak[2] {};
        int hold[2] {}, clip[2] {};
    };

    // the tempo: a readout, four beats of a bar with a pulse, and the bar's progress
    class TempoStrip : public juce::Component
    {
    public:
        void update (float bpmNow, bool playingNow, bool syncedNow, float phaseNow, double beatPosNow, float pulseNow)
        {
            bpm = bpmNow; playing = playingNow; synced = syncedNow; phase = phaseNow; beatIndex = (int) (((long long) std::floor (beatPosNow)) & 3); pulse = pulseNow;
        }

        void paint (Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const float tt = (float) nowSeconds();
            g.setGradientFill (juce::ColourGradient (Colour (0xff0b1215), 0.0f, 0.0f, Colour (0xff090d10), 0.0f, b.getHeight(), false));
            const auto cardPath = chamferPath (b.reduced (0.5f), 5.0f);
            g.fillPath (cardPath);
            glowAt (g, { 200.0f, b.getCentreY() }, 120.0f, L::kGold, 0.04f + 0.06f * pulse);
            g.setColour (L::kLine);
            g.strokePath (cardPath, juce::PathStrokeType (1.0f));

            g.setColour (L::kGoldHi);
            g.setFont (monoFont (26.0f));
            g.drawText (juce::String (bpm, 1), 16, 4, 120, b.getHeight() - 8.0f, juce::Justification::centredLeft, false);
            g.setColour (L::kDim);
            g.setFont (titleFont (11.0f, 0.2f));
            g.drawText ("BPM", 112, 10, 40, 14, juce::Justification::centredLeft, false);
            g.setFont (monoFont (11.0f));
            g.drawText ("4/4", 112, 28, 40, 14, juce::Justification::centredLeft, false);

            // four beats
            for (int i = 0; i < 4; ++i)
            {
                const Pt c (190.0f + 44.0f * (float) i, b.getCentreY());
                const bool now = i == beatIndex;
                if (now)
                {
                    const float ring = 8.0f + 20.0f * clamp01 (phase);
                    g.setColour (L::kGold.withAlpha ((1.0f - clamp01 (phase)) * 0.55f));
                    g.drawEllipse (c.x - ring, c.y - ring, ring * 2.0f, ring * 2.0f, 1.4f);
                    glowAt (g, c, 22.0f, L::kGold, 0.35f + 0.5f * pulse);
                }
                g.setColour (now ? L::kGoldHi : (i < beatIndex ? L::kGold.withAlpha (0.45f) : L::kLine));
                const float r = now ? 5.5f + 2.0f * pulse : 4.0f;
                g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
                g.setColour (L::kDim);
                g.setFont (monoFont (8.5f));
                g.drawText (juce::String (i + 1), Rf (c.x - 8.0f, c.y + 10.0f, 16.0f, 11.0f), juce::Justification::centred, false);
            }
            // the bar
            const Rf bar (380.0f, b.getCentreY() - 3.0f, 300.0f, 6.0f);
            g.setColour (Colour (0xff131d20));
            g.fillRoundedRectangle (bar, 3.0f);
            const float prog = ((float) beatIndex + clamp01 (phase)) / 4.0f;
            g.setGradientFill (juce::ColourGradient (L::kTeal.withAlpha (0.3f), bar.getX(), 0.0f, L::kGoldHi, bar.getX() + bar.getWidth() * prog, 0.0f, false));
            g.fillRoundedRectangle (bar.withWidth (juce::jmax (3.0f, bar.getWidth() * prog)), 3.0f);
            glowAt (g, { bar.getX() + bar.getWidth() * prog, bar.getCentreY() }, 14.0f, L::kGoldHi, 0.6f);
            for (int i = 0; i <= 4; ++i)
            {
                g.setColour (L::kLine);
                g.fillRect (bar.getX() + bar.getWidth() * (float) i / 4.0f - 0.5f, bar.getY() - 5.0f, 1.0f, bar.getHeight() + 10.0f);
            }
            // the clock's state
            const Pt lamp (718.0f, b.getCentreY());
            const Colour sc = playing ? L::kTeal : (synced ? L::kDim : L::kGold);
            glowAt (g, lamp, 12.0f, sc, playing ? 0.6f + 0.2f * std::sin (tt * 4.0f) : 0.25f);
            g.setColour (sc);
            g.fillEllipse (lamp.x - 3.5f, lamp.y - 3.5f, 7.0f, 7.0f);
            g.setColour (playing ? L::kInk : L::kDim);
            g.setFont (titleFont (10.0f, 0.18f));
            g.drawText (playing ? "HOST PLAYING" : (synced ? "HOST STOPPED" : "FREE TEMPO"), 730, 0, 106, (int) b.getHeight(), juce::Justification::centredLeft, false);
        }

    private:
        float bpm = 120.0f, phase = 0.0f, pulse = 0.0f;
        bool playing = false, synced = true;
        int beatIndex = 0;
    };

    class MasterPanel : public PanelBase
    {
    public:
        explicit MasterPanel (ConfluxProcessor& p) : PanelBase (p, 0x3a57e9u), eq (p)
        {
            addAndMakeVisible (eq);          eq.setBounds (0, 20, 560, 300);
            addAndMakeVisible (meters);      meters.setBounds (580, 20, 260, 300);
            addAndMakeVisible (strip);       strip.setBounds (0, 442, kW, 54);

            auto dial = [this, &p] (std::unique_ptr<Dial>& d, int param, const juce::String& label, Colour c, int x)
            {
                d = std::make_unique<Dial> (p, param, label, c, Dial::medium);
                d->setBounds (x, 350, 80, 80);
                addAndMakeVisible (*d);
            };
            dial (pan, pMasPan, "Pan", L::kGold, 10);
            dial (width, pMasWidth, "Width", L::kGold, 100);
            dial (mix, pMix, "Mix", L::kTeal, 232);
            dial (output, pOutput, "Output", L::kTeal, 322);
            dial (ceiling, pCeiling, "Ceiling", kRed(), 412);
            dial (tempo, pBpm, "Tempo", L::kVioletHi, 540);

            link = std::make_unique<Lamp> (p, pLink, "L/R Link", L::kTeal);
            syncHost = std::make_unique<Lamp> (p, pSyncHost, "Sync to Host", L::kGold);
            link->setBounds (650, 356, 190, 28);
            syncHost->setBounds (650, 392, 190, 28);
            addAndMakeVisible (*link); addAndMakeVisible (*syncHost);
            matchLamp = std::make_unique<Lamp> (p, pMatch, "Match Loudness", L::kTeal);
            matchLamp->setBounds (650, 322, 190, 28);
            addAndMakeVisible (*matchLamp);
        }

        void paint (Graphics& g) override
        {
            paintBackdrop (g);
            sectionTitle (g, "After the ring: master EQ", 0, 2, 300, L::kTeal);
            sectionTitle (g, "Output", 580, 2, 200, L::kTeal);
            sectionTitle (g, "Stereo", 10, 330, 160, L::kGold);
            sectionTitle (g, "Level", 232, 330, 200, L::kTeal);
            sectionTitle (g, "Tempo", 540, 330, 100, L::kVioletHi);
            g.setColour (L::kLine.withAlpha (0.7f));
            g.fillRect (0, 326, kW, 1);
            g.fillRect (210, 332, 1, 100);
            g.fillRect (522, 332, 1, 100);
            g.fillRect (634, 332, 1, 100);
        }

        void onTick() override
        {
            eq.update (view.bands, haveView, t);
            meters.update (view.outL, view.outR, haveView, t);
            const bool synced = pint (proc, pSyncHost) != 0;
            const bool hostPlaying = haveView && view.playing;
            const float bpmNow = (synced && hostPlaying) || (haveView && synced) ? view.bpm : pv (proc, pBpm);
            strip.update (haveView ? bpmNow : pv (proc, pBpm), hostPlaying, synced, view.beat, beatPos, beatPulse());
            // the free tempo does nothing while a playing host sets it
            tempo->setAlpha (synced && hostPlaying ? 0.4f : 1.0f);
            tempo->lit = synced && hostPlaying ? 0.0f : beatPulse() * 0.7f;
            ceiling->lit = clamp01 (juce::jmax (view.outL, view.outR) * 1.1f - 0.1f);
            mix->lit = pnorm (proc, pMix) * 0.6f;
        }

    private:
        EqView eq;
        MeterPair meters;
        TempoStrip strip;
        std::unique_ptr<Dial> pan, width, mix, output, ceiling, tempo;
        std::unique_ptr<Lamp> link, syncHost, matchLamp;
    };

}   // anonymous namespace

//==============================================================================
std::unique_ptr<ConfluxPanel> makeSigilsPanel   (ConfluxProcessor& p) { return std::make_unique<SigilsPanel> (p); }
std::unique_ptr<ConfluxPanel> makePerformPanel  (ConfluxProcessor& p) { return std::make_unique<PerformPanel> (p); }
std::unique_ptr<ConfluxPanel> makeGrimoirePanel (ConfluxProcessor& p) { return std::make_unique<GrimoirePanel> (p); }
std::unique_ptr<ConfluxPanel> makeMasterPanel   (ConfluxProcessor& p) { return std::make_unique<MasterPanel> (p); }

}   // namespace cfx
