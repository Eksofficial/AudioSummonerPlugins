#include "LeviathanEditor.h"

using namespace lvt;

namespace
{
    void leviathanPalette()
    {
        // Classic: the deep - black-green water, bioluminescent teal, drowned gold
        skc::classic() = { juce::Colour (0xff071114), juce::Colour (0xff0d1a1f), juce::Colour (0xff081a22), juce::Colour (0xff1f3a44),
                           juce::Colour (0xff2a4d58), juce::Colour (0xffd9eef2), juce::Colour (0xff7e9aa2), juce::Colour (0xff3fd0c8),
                           juce::Colour (0xffe8c37a), juce::Colour (0xffe06a5a), juce::Colour (0xff123038), juce::Colour (0xffe8fffd),
                           juce::Colour (0xff6ff5ea), juce::Colour (0xff0d1a1f), juce::Colour (0xff16444a) };
        // Grimoire: this plugin's own colour
        skc::grimoireAccent() = { juce::Colour (0xff2fb8c4), juce::Colour (0xff6fe3ea), juce::Colour (0xffd8b46a), juce::Colour (0xff0b2228) };
    }

    constexpr float kMaxDepth = 200.0f;

    // ---- the small pictures of the cards (150 x 46 drawings scaled into the card's picture box); each follows its card's settings
    struct Art
    {
        juce::Rectangle<float> r; float sx, sy;
        Art (juce::Rectangle<float> box) : r (box), sx (box.getWidth() / 150.0f), sy (box.getHeight() / 46.0f) {}
        juce::Point<float> at (float x, float y) const { return { r.getX() + x * sx, r.getY() + y * sy }; }
        void dot (juce::Graphics& g, float x, float y, float rad) const { const auto p = at (x, y); g.fillEllipse (p.x - rad * sx, p.y - rad * sy, rad * 2.0f * sx, rad * 2.0f * sy); }
        void ring (juce::Graphics& g, float x, float y, float rx, float ry, float w = 1.0f) const
        { const auto p = at (x, y); g.drawEllipse (p.x - rx * sx, p.y - ry * sy, rx * 2.0f * sx, ry * 2.0f * sy, w); }
        void line (juce::Graphics& g, float x0, float y0, float x1, float y1, float w = 1.0f) const { g.drawLine (juce::Line<float> (at (x0, y0), at (x1, y1)), w); }
    };

    float norm01 (LeviathanProcessor& p, int idx) { return juce::jlimit (0.0f, 1.0f, (p.getParam (idx) - kParams[idx].lo) / (kParams[idx].hi - kParams[idx].lo)); }

    // THE DIVE: the waterline, you above or below it at your depth, the squeeze of the pressure round you
    void artDive (juce::Graphics& g, juce::Rectangle<float> box, LeviathanProcessor& p)
    {
        const Art a (box);
        const float sub = norm01 (p, pSubmerge), dep = std::log1p (p.getParam (pDepth)) / std::log1p (kMaxDepth), pr = norm01 (p, pPressure);
        const float wl = 9.0f;
        g.setColour (skc::steel.withAlpha (0.05f + 0.25f * sub));
        g.fillRect (juce::Rectangle<float> (a.at (8, wl), a.at (142, 46)));
        juce::Path w;
        w.startNewSubPath (a.at (8, wl));
        for (int i = 1; i <= 24; ++i) w.lineTo (a.at (8.0f + 134.0f * (float) i / 24.0f, wl + 1.6f * std::sin ((float) i * 0.9f)));
        g.setColour (skc::spark.withAlpha (0.8f));
        g.strokePath (w, juce::PathStrokeType (1.0f));
        const float y = sub < 0.5f ? 2.0f : wl + 6.0f + 28.0f * dep;
        const float half = 26.0f - 14.0f * pr;   // the brackets close in with the pump
        g.setColour (skc::brass.withAlpha (0.35f + 0.5f * pr));
        for (int s = -1; s <= 1; s += 2)
        {
            a.line (g, 75.0f + s * half, y - 5.0f, 75.0f + s * half, y + 5.0f, 1.1f);
            a.line (g, 75.0f + s * half, y - 5.0f, 75.0f + s * (half - 4.0f), y - 5.0f, 1.1f);
            a.line (g, 75.0f + s * half, y + 5.0f, 75.0f + s * (half - 4.0f), y + 5.0f, 1.1f);
        }
        g.setColour (skc::brass);
        a.dot (g, 75, juce::jlimit (2.0f, 42.0f, y), 3.2f);
    }

    // THE WATER: a trace that loses its sparkle with the muffle, and a tail that lengthens with the reverb
    void artWater (juce::Graphics& g, juce::Rectangle<float> box, LeviathanProcessor& p)
    {
        const Art a (box);
        const float mu = norm01 (p, pMuffle), tl = std::log (p.getParam (pTail) / 0.4f) / std::log (14.0f / 0.4f);
        juce::Path w;
        for (int i = 0; i <= 50; ++i)
        {
            const float u = (float) i / 50.0f, x = 10.0f + 60.0f * u;
            const float y = 23.0f - 12.0f * (std::sin (u * 14.0f) * 0.7f + (1.0f - mu) * 0.5f * std::sin (u * 61.0f)) * (1.0f - 0.35f * mu);
            if (i == 0) w.startNewSubPath (a.at (x, y)); else w.lineTo (a.at (x, y));
        }
        g.setColour (skc::spark.withAlpha (0.9f - 0.35f * mu));
        g.strokePath (w, juce::PathStrokeType (1.1f));
        const int bars = 5 + (int) std::lround (14.0f * tl);   // the tail: bars dying away, longer the longer the tail
        g.setColour (skc::brass);
        for (int i = 0; i < bars; ++i)
        {
            const float u = (float) i / (float) juce::jmax (1, bars - 1), h = 16.0f * std::pow (1.0f - u, 1.4f) + 1.5f;
            g.setOpacity (0.9f - 0.6f * u);
            a.line (g, 76.0f + 62.0f * (float) i / 19.0f, 23.0f - h, 76.0f + 62.0f * (float) i / 19.0f, 23.0f + h, 1.2f);
        }
    }

    // THE SONG: the whale, drawn bolder and its song rippling further the more it sings
    void artSong (juce::Graphics& g, juce::Rectangle<float> box, LeviathanProcessor& p)
    {
        const Art a (box);
        const float wh = norm01 (p, pWhale);
        juce::Path body;
        body.addEllipse (a.at (44, 18).x, a.at (44, 18).y, 62.0f * a.sx, 14.0f * a.sy);
        body.startNewSubPath (a.at (46, 25)); body.lineTo (a.at (30, 16)); body.lineTo (a.at (32, 26)); body.lineTo (a.at (30, 36)); body.closeSubPath();
        g.setColour (skc::spark.withAlpha (0.25f + 0.65f * wh));
        g.strokePath (body, juce::PathStrokeType (1.1f));
        const int n = 1 + (int) std::lround (wh * 3.0f);
        for (int k = 1; k <= n; ++k)
        {
            g.setColour (skc::brass.withAlpha (0.2f + 0.6f * wh * (1.0f - 0.18f * (float) k)));
            a.ring (g, 106.0f, 24.0f, 8.0f * (float) k, 5.0f * (float) k, 1.0f);
        }
    }

    // THE BEAST: you on the left, its eye at the distance, glowing as loud as its level
    void artBeast (juce::Graphics& g, juce::Rectangle<float> box, LeviathanProcessor& p)
    {
        const Art a (box);
        const float lv = norm01 (p, pCreatureLevel);
        const float dn = std::log1p (p.getParam (pCreatureDist)) / std::log1p (500.0f);   // 0.3 near .. 1 far
        const float ex = 40.0f + 90.0f * dn, er = 11.0f - 6.0f * dn;
        g.setColour (skc::steel.withAlpha (0.5f));
        for (float x = 20.0f; x < ex - er - 4.0f; x += 7.0f) a.line (g, x, 23, x + 3.0f, 23, 1.0f);
        g.setColour (skc::spark);
        a.dot (g, 14, 23, 2.5f);
        g.setColour (skc::alert.withAlpha (0.05f + 0.25f * lv));
        a.dot (g, ex, 23, er * 1.7f);
        g.setColour (skc::steel.withAlpha (0.4f + 0.5f * lv));
        a.ring (g, ex, 23, er, er * 0.6f, 1.3f);
        g.setColour (skc::alert.withAlpha (0.35f + 0.65f * lv));
        a.dot (g, ex, 23, er * 0.2f * (0.6f + 0.8f * lv));
    }

    // THE SEAL: the stereo field (width), the dry sound in its middle, and the ceiling drawn over it
    void artSeal (juce::Graphics& g, juce::Rectangle<float> box, LeviathanProcessor& p)
    {
        const Art a (box);
        const float wd = norm01 (p, pWidth), dr = norm01 (p, pDry), ce = norm01 (p, pCeiling);   // ce: 0 = -12 dB, 1 = 0 dB
        const float cy = 12.0f + 8.0f * (1.0f - ce);
        g.setColour (skc::alert.withAlpha (0.7f));
        for (float x = 14.0f; x < 136.0f; x += 8.0f) a.line (g, x, cy, x + 4.0f, cy, 1.1f);
        const float rx = 10.0f + 56.0f * wd;
        g.setColour (skc::brass.withAlpha (0.8f));
        a.ring (g, 75, 33, rx, 9, 1.2f);
        g.setColour (skc::spark.withAlpha (0.08f + 0.6f * dr));
        a.dot (g, 75, 33, 5);
        g.setColour (skc::brass.withAlpha (0.5f));
        a.line (g, 75.0f - rx, 33, 75.0f - rx + 4.0f, 33, 1.5f);
        a.line (g, 75.0f + rx - 4.0f, 33, 75.0f + rx, 33, 1.5f);
    }

    // a small gold caption on the plate (SPACE, CREATURE): paints text, takes no clicks
    class Caption : public juce::Component
    {
    public:
        explicit Caption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (skc::brass);
            g.setFont (grimoire::on() ? grimoire::display (13.0f).withExtraKerningFactor (0.1f) : skc::title (10.5f));
            g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
        }
    private:
        juce::String text;
    };

    // the small gear in the plate's corner: opens the extras (what the old OUTPUT page held besides Width, Dry and Ceiling)
    class GearButton : public juce::Button
    {
    public:
        GearButton() : juce::Button ("extras") {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto b = getLocalBounds().toFloat().reduced (3.0f);
            const auto c = b.getCentre();
            const float r = b.getWidth() * 0.5f;
            g.setColour (down || over ? skc::text : skc::brass);
            for (int i = 0; i < 8; ++i)
            {
                const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi;
                g.drawLine (c.x + std::cos (a) * r * 0.7f, c.y + std::sin (a) * r * 0.7f, c.x + std::cos (a) * r, c.y + std::sin (a) * r, 2.2f);
            }
            g.drawEllipse (c.x - r * 0.68f, c.y - r * 0.68f, r * 1.36f, r * 1.36f, 1.4f);
            g.drawEllipse (c.x - r * 0.26f, c.y - r * 0.26f, r * 0.52f, r * 0.52f, 1.2f);
        }
    };

    // headphones, LFE send, lock randomness and reseed
    class ExtrasPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit ExtrasPanel (LeviathanProcessor& p)
            : proc (p), phones (p, p.headphonesParam(), "Headphones (Binaural)"), lfe (p, p.lfeParam(), "LFE Send"),
              lock (p, p.lockParam(), "Lock Randomness (repeatable)"), reseed ("RESEED")
        {
            reseed.onClick = [&p] { p.reroll(); };
            reseed.setTooltip ("Roll new random detail for the water and the creatures.");
            for (juce::Component* c : { (juce::Component*) &phones, (juce::Component*) &lfe, (juce::Component*) &lock, (juce::Component*) &reseed })
                addAndMakeVisible (c);
            setSize (320, 10 + 26 * 3 + 28 + 10);
            timerCallback();
            sk::motion::decorateSliders (*this);
            startTimerHz (5);
        }
        ~ExtrasPanel() override { stopTimer(); }
        void resized() override
        {
            int y = 10;
            for (juce::Component* c : { (juce::Component*) &phones, (juce::Component*) &lfe, (juce::Component*) &lock })
            {
                c->setBounds (10, y, getWidth() - 20, 22);
                y += 26;
            }
            reseed.setBounds (10, y, getWidth() - 20, 28);
        }
        void paint (juce::Graphics& g) override { g.fillAll (skc::bg); }

    private:
        void timerCallback() override
        {
            // the same rule as the kit's output section: LFE and Headphones only matter in some output modes
            const bool surround = proc.getOutputMode() >= 2;
            lfe.setDimmed (! surround, "5.1 / 7.1 only");
            phones.setAlpha (surround ? 0.4f : 1.0f);
            phones.setInterceptsMouseClicks (! surround, ! surround);
        }
        LeviathanProcessor& proc;
        sk::ui::ToggleRow phones;
        sk::ui::Row lfe;
        sk::ui::ToggleRow lock;
        sk::ui::TextButton reseed;
    };
}

juce::AudioProcessorEditor* LeviathanTraits::createEditor (sk::SkProcessorBase& p)
{
    leviathanPalette();
    return sk::ui::makeEditor<LeviathanEditor> (static_cast<LeviathanProcessor&> (p));
}

//==============================================================================
LeviMap::LeviMap (LeviathanProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
}

float LeviMap::yForDepth (float d) const
{
    const float top = surfaceY() + 12.0f, bot = floorY() - 14.0f;
    return top + (bot - top) * std::log1p (juce::jlimit (0.0f, kMaxDepth, d)) / std::log1p (kMaxDepth);
}

float LeviMap::depthForY (float y) const
{
    const float top = surfaceY() + 12.0f, bot = floorY() - 14.0f;
    const float u = juce::jlimit (0.0f, 1.0f, (y - top) / (bot - top));
    return std::expm1 (u * std::log1p (kMaxDepth));
}

void LeviMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    depthShown += ((haveView ? view.depth : param (pDepth)) - depthShown) * 0.25f;
}

void LeviMap::drawFloor (juce::Graphics& g, int space)
{
    const float w = (float) getWidth(), fy = floorY();
    juce::Path floor;
    floor.startNewSubPath (0.0f, (float) getHeight());
    for (float x = 0.0f; x <= w; x += 10.0f)
        floor.lineTo (x, fy + 6.0f * std::sin (x * 0.02f) + 4.0f * std::sin (x * 0.053f + 1.0f));
    floor.lineTo (w, (float) getHeight());
    floor.closeSubPath();
    g.setColour (skc::tree.brighter (0.15f));
    g.fillPath (floor);

    switch (space)
    {
        case 1:   // kelp
            for (int k = 0; k < 9; ++k)
            {
                const float x = 30.0f + (w - 60.0f) * (float) k / 8.0f + 10.0f * std::sin ((float) k * 7.3f);
                juce::Path s;
                s.startNewSubPath (x, fy + 4.0f);
                const float h = 60.0f + 28.0f * std::sin ((float) k * 2.1f);
                for (int i = 1; i <= 8; ++i)
                {
                    const float u = (float) i / 8.0f;
                    s.lineTo (x + 10.0f * u * std::sin ((float) time * 0.8f + (float) k + u * 3.0f), fy - h * u);
                }
                g.setColour (skc::tree.brighter (0.6f).withAlpha (0.8f));
                g.strokePath (s, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            break;
        case 2:   // trench walls
        {
            juce::Path l, r;
            l.startNewSubPath (0.0f, surfaceY() + 40.0f); l.lineTo (w * 0.22f, fy - 24.0f); l.lineTo (w * 0.36f, (float) getHeight()); l.lineTo (0.0f, (float) getHeight()); l.closeSubPath();
            r.startNewSubPath (w, surfaceY() + 50.0f); r.lineTo (w * 0.8f, fy - 20.0f); r.lineTo (w * 0.64f, (float) getHeight()); r.lineTo (w, (float) getHeight()); r.closeSubPath();
            g.setColour (skc::bg.withAlpha (0.85f));
            g.fillPath (l); g.fillPath (r);
            break;
        }
        case 3:   // the wreck
        {
            const float x = w * 0.66f;
            juce::Path hull;
            hull.startNewSubPath (x - 70.0f, fy - 20.0f);
            hull.lineTo (x + 60.0f, fy - 30.0f);
            hull.quadraticTo (x + 52.0f, fy, x + 24.0f, fy + 4.0f);
            hull.lineTo (x - 54.0f, fy + 4.0f);
            hull.closeSubPath();
            g.setColour (skc::panel.brighter (0.2f));
            g.fillPath (hull);
            g.setColour (skc::line);
            g.strokePath (hull, juce::PathStrokeType (1.5f));
            g.drawLine (x - 8.0f, fy - 26.0f, x + 14.0f, fy - 96.0f, 3.0f);   // broken mast
            g.drawLine (x + 2.0f, fy - 66.0f, x + 32.0f, fy - 60.0f, 2.0f);
            break;
        }
        default: break;
    }
}

void LeviMap::drawCreature (juce::Graphics& g, int kind, juce::Point<float> p, float s, float call, float facing)
{
    const auto c = skc::steel.withAlpha (0.55f + 0.4f * call);
    glow (g, p, 40.0f * s, skc::brass, 0.08f + 0.4f * call);
    g.setColour (c);
    const auto t = juce::AffineTransform::scale (facing * s, s).translated (p);
    juce::Path body;
    switch (kind)
    {
        case 1:   // the Drowned Choir: pale hollow faces, mouths open
            for (int k = 0; k < 3; ++k)
            {
                const float ox = (float) (k - 1) * 26.0f, oy = 6.0f * std::sin ((float) time * 0.6f + (float) k * 2.0f) - (k == 1 ? 6.0f : 0.0f);
                const juce::Point<float> c0 = juce::Point<float> (ox, oy).transformedBy (t);
                g.setColour (c);
                g.drawEllipse (c0.x - 9.0f * s, c0.y - 12.0f * s, 18.0f * s, 24.0f * s, 1.3f);
                g.setColour (skc::bg);
                g.fillEllipse (c0.x - 5.0f * s, c0.y - 5.0f * s, 3.5f * s, 3.0f * s);
                g.fillEllipse (c0.x + 1.5f * s, c0.y - 5.0f * s, 3.5f * s, 3.0f * s);
                const float m = 3.0f + 5.0f * call;
                g.fillEllipse (c0.x - 2.5f * s, c0.y + 2.0f * s, 5.0f * s, m * s);
                g.setColour (c.withAlpha (0.3f));
                g.drawLine (c0.x, c0.y + 12.0f * s, c0.x + 4.0f * std::sin ((float) time + (float) k), c0.y + 34.0f * s, 1.0f);
            }
            break;
        case 2:   // the Leviathan: a long serpent with a glowing eye
        {
            juce::Path sp;
            sp.startNewSubPath (-70.0f, 0.0f);
            for (int i = 1; i <= 14; ++i)
            {
                const float u = (float) i / 14.0f;
                sp.lineTo (-70.0f + 150.0f * u, 10.0f * std::sin (u * 9.0f + (float) time * 1.5f));
            }
            g.strokePath (sp, juce::PathStrokeType (14.0f * (0.6f + 0.4f * s), juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);
            juce::Point<float> eye (-64.0f, -3.0f);
            eye.applyTransform (t);
            glow (g, eye, 12.0f, skc::alert, 0.4f + 0.6f * call);
            g.setColour (skc::alert);
            g.fillEllipse (eye.x - 2.5f, eye.y - 2.5f, 5.0f, 5.0f);
            break;
        }
        case 3:   // Whispers: smoke curls that circle you
            for (int k = 0; k < 4; ++k)
            {
                juce::Path w;
                const float a0 = (float) time * 0.7f + (float) k * 1.57f;
                for (int i = 0; i <= 16; ++i)
                {
                    const float u = (float) i / 16.0f;
                    const float rr = 8.0f + 26.0f * u;
                    const juce::Point<float> q (std::cos (a0 + u * 4.0f) * rr, std::sin (a0 + u * 4.0f) * rr * 0.5f);
                    if (i == 0) w.startNewSubPath (q); else w.lineTo (q);
                }
                g.setColour (c.withAlpha (0.25f + 0.5f * call));
                g.strokePath (w, juce::PathStrokeType (1.2f), t);
            }
            break;
        case 4:   // the Deep One: one vast eye, and reaching arms
        {
            for (int k = 0; k < 6; ++k)
            {
                juce::Path arm;
                const float base = -0.8f + (float) k * 0.32f;
                arm.startNewSubPath (0.0f, 0.0f);
                for (int i = 1; i <= 10; ++i)
                {
                    const float u = (float) i / 10.0f;
                    arm.lineTo (std::sin (base) * 70.0f * u + 8.0f * std::sin (u * 6.0f + (float) time * 0.8f + (float) k),
                                -std::cos (base) * 60.0f * u * -1.0f);
                }
                g.setColour (c.withAlpha (0.5f));
                g.strokePath (arm, juce::PathStrokeType (3.0f * (1.0f - 0.0f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::scale (s, s).translated (p));
            }
            const float er = 16.0f * s;
            g.setColour (skc::bg);
            g.fillEllipse (p.x - er * 1.5f, p.y - er, er * 3.0f, er * 2.0f);
            g.setColour (c);
            g.drawEllipse (p.x - er * 1.5f, p.y - er, er * 3.0f, er * 2.0f, 1.5f);
            glow (g, p, er * 2.0f, skc::alert, 0.3f + 0.6f * call);
            g.setColour (skc::alert);
            g.fillEllipse (p.x - er * 0.25f, p.y - er * 0.85f, er * 0.5f, er * 1.7f);
            break;
        }
        default: break;
    }
}

void LeviMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const auto b = getLocalBounds().toFloat();
    const float sy = surfaceY();
    const int space = juce::jlimit (0, 4, (int) std::lround (param (pSpace)));
    const float sub = haveView ? view.submerge : param (pSubmerge) / 100.0f;

    // sky, and water darkening with depth
    g.setGradientFill (juce::ColourGradient (skc::steel.withAlpha (0.12f), 0.0f, 0.0f, skc::mapBg, 0.0f, sy, false));
    g.fillRect (b.withHeight (sy));
    g.setGradientFill (juce::ColourGradient (skc::brass.withAlpha (0.16f), 0.0f, sy, skc::bg, 0.0f, floorY(), false));
    g.fillRect (b.withTrimmedTop (sy));

    // light rays from the surface
    for (int k = 0; k < 6; ++k)
    {
        const float x = b.getWidth() * ((float) k + 0.5f) / 6.0f + 20.0f * std::sin ((float) time * 0.3f + (float) k);
        juce::Path ray;
        ray.addTriangle (x - 8.0f, sy, x + 8.0f, sy, x + 40.0f, sy + 150.0f);
        g.setColour (skc::spark.withAlpha (0.035f));
        g.fillPath (ray);
    }

    drawFloor (g, space);

    // the surface: waves, or ice
    if (space == 4)
    {
        juce::Path ice;
        ice.startNewSubPath (0.0f, 0.0f);
        ice.lineTo (0.0f, sy);
        for (float x = 0.0f; x <= b.getWidth(); x += 18.0f)
        {
            ice.lineTo (x + 6.0f, sy + 10.0f + 8.0f * std::abs (std::sin (x * 0.13f)));
            ice.lineTo (x + 18.0f, sy);
        }
        ice.lineTo (b.getWidth(), 0.0f);
        ice.closeSubPath();
        g.setColour (skc::spark.withAlpha (0.25f));
        g.fillPath (ice);
    }
    {
        juce::Path wave;
        wave.startNewSubPath (0.0f, sy);
        for (float x = 0.0f; x <= b.getWidth(); x += 6.0f)
            wave.lineTo (x, sy + 3.0f * std::sin (x * 0.04f + (float) time * 1.6f) + 1.5f * std::sin (x * 0.11f - (float) time));
        g.setColour (skc::spark.withAlpha (0.7f));
        g.strokePath (wave, juce::PathStrokeType (1.6f));
    }

    // depth scale on the left
    g.setFont (skc::sans (8.5f, true));
    for (float d : { 0.0f, 5.0f, 20.0f, 50.0f, 100.0f, 200.0f })
    {
        const float y = yForDepth (d);
        g.setColour (skc::line.withAlpha (0.6f));
        g.fillRect (fieldL + 8.0f, y, 8.0f, 1.0f);
        g.setColour (skc::dim);
        g.drawText (juce::String ((int) d) + " m", juce::Rectangle<float> (fieldL + 20.0f, y - 6.0f, 50.0f, 12.0f), juce::Justification::centredLeft, false);
    }

    const float cx = fieldCx(), halfW = 0.5f * (fieldR - fieldL);
    const float youY = sub < 0.5f ? sy - 18.0f : yForDepth (depthShown);
    const juce::Point<float> you (cx, youY);

    // sonar rings
    if (haveView && view.sincePing < 2.5f)
    {
        const float r = view.sincePing * 260.0f;
        g.setColour (skc::alert.withAlpha (0.5f * (1.0f - view.sincePing / 2.5f)));
        g.drawEllipse (you.x - r, you.y - r, r * 2.0f, r * 2.0f, 1.5f);
        const float back = 2.0f * view.sonarRange / 1480.0f;
        if (view.sincePing > back)
        {
            const float r2 = juce::jmax (0.0f, 300.0f - (view.sincePing - back) * 260.0f);
            g.setColour (skc::alert.withAlpha (0.35f * (1.0f - view.sincePing / 2.5f)));
            g.drawEllipse (you.x - r2, you.y - r2, r2 * 2.0f, r2 * 2.0f, 1.0f);
        }
    }

    // the creature
    if (haveView && view.creature > 0)
    {
        const float d = view.creatureDist;
        const float hx = std::sin (view.creatureAz) * (halfW - 40.0f) * juce::jlimit (0.15f, 1.0f, std::log1p (d) / std::log1p (500.0f) * 1.25f);
        float y = youY;
        if (view.creature == 4) y = floorY() - 34.0f;
        else if (view.creature == 2) y = juce::jmin (floorY() - 24.0f, youY + 40.0f + 14.0f * std::sin ((float) time * 0.2f));
        else if (view.creature == 3) y = juce::jmax (sy + 20.0f, youY - 30.0f);
        else y = youY + 20.0f * std::cos (view.creatureAz);
        if (view.encMode == 2) y = juce::jmap (juce::jlimit (0.0f, 1.0f, (view.prox - 0.3f) / 0.7f), y, sy + 22.0f);   // it rises to the surface
        const float scale = juce::jlimit (0.3f, 0.9f, 60.0f / (d + 20.0f) + 0.3f);
        const float facing = std::cos (view.creatureAz * 0.5f + (float) time * 0.01f) > 0.0f ? -1.0f : 1.0f;
        drawCreature (g, view.creature, { cx + hx, y }, scale, view.creatureCall, facing);
    }

    // the surfacing: the water breaks
    if (haveView && view.surge > 0.02f)
    {
        g.setColour (skc::spark.withAlpha (0.5f * view.surge));
        g.fillRect (fieldL, sy - 2.0f, fieldR - fieldL, 4.0f);
        for (int r = 1; r <= 3; ++r)
        {
            const float rr = (1.0f - view.surge) * 90.0f * (float) r + 10.0f;
            g.setColour (skc::spark.withAlpha (0.4f * view.surge / (float) r));
            g.drawEllipse (cx + std::sin (view.creatureAz) * 100.0f - rr, sy - rr * 0.12f, rr * 2.0f, rr * 0.24f, 1.2f);
        }
    }

    // whales singing far off: long dark shapes at the edge of the light
    if (haveView)
        for (int k = 0; k < Dsp::NWH; ++k)
        {
            const float lv = view.whaleLevel[(size_t) k];
            if (lv <= 0.01f) continue;
            const float wx = cx + std::sin (view.whaleAz[(size_t) k]) * (halfW - 50.0f);
            const float wy = juce::jmin (floorY() - 24.0f, youY + 30.0f + 14.0f * (float) k) + 6.0f * std::sin ((float) time * 0.3f + (float) k);
            const float dir = std::sin (view.whaleAz[(size_t) k]) > 0.0f ? -1.0f : 1.0f;
            juce::Path w;
            w.addEllipse (wx - 34.0f, wy - 7.0f, 68.0f, 14.0f);
            w.startNewSubPath (wx - dir * 32.0f, wy);
            w.lineTo (wx - dir * 48.0f, wy - 9.0f + 3.0f * std::sin ((float) time * 1.3f));
            w.lineTo (wx - dir * 46.0f, wy + 1.0f);
            w.lineTo (wx - dir * 48.0f, wy + 9.0f + 3.0f * std::sin ((float) time * 1.3f));
            w.closeSubPath();
            g.setColour (skc::spark.withAlpha (0.12f + 0.35f * lv));
            g.strokePath (w, juce::PathStrokeType (1.2f));
            for (int r = 1; r <= 2; ++r)   // its song, rippling out
            {
                const float rr = 20.0f + std::fmod ((float) time * 24.0f + (float) r * 30.0f, 60.0f);
                g.setColour (skc::spark.withAlpha (0.25f * lv * (1.0f - rr / 80.0f)));
                g.drawEllipse (wx - rr, wy - rr * 0.4f, rr * 2.0f, rr * 0.8f, 1.0f);
            }
        }

    // the siren: a pale light drifting above you
    if (haveView && view.sirenLevel > 0.01f)
    {
        const juce::Point<float> sp (cx + std::sin (view.sirenAz) * 140.0f, juce::jmax (sy + 18.0f, youY - 50.0f) + 5.0f * std::sin ((float) time * 0.8f));
        glow (g, sp, 26.0f, juce::Colour (0xffcfe8ff), 0.15f + 0.4f * view.sirenLevel);
        g.setColour (juce::Colour (0xffeaf6ff).withAlpha (0.4f + 0.5f * view.sirenLevel));
        g.fillEllipse (sp.x - 2.5f, sp.y - 2.5f, 5.0f, 5.0f);
    }

    // the undertow: currents swirling around you
    if (haveView && view.undertow > 0.01f)
        for (int k = 0; k < 3; ++k)
        {
            const float r = 34.0f + 16.0f * (float) k;
            juce::Path arc;
            const float a0 = view.swirl + (float) k * 2.1f;
            arc.addCentredArc (you.x, you.y, r, r * 0.55f, 0.0f, a0, a0 + 1.6f, true);
            g.setColour (skc::spark.withAlpha (0.35f * view.undertow * (1.0f - 0.25f * (float) k)));
            g.strokePath (arc, juce::PathStrokeType (1.0f));
        }

    drawListener (g, you, 0.0f, sub < 0.5f ? "ABOVE" : "YOU");

    // pressure: the edges close in with the pump
    if (haveView && param (pPressure) > 1.0f)
    {
        const float k = view.pump * param (pPressure) / 100.0f;
        g.setGradientFill (juce::ColourGradient (skc::bg.withAlpha (0.0f), b.getCentreX(), b.getCentreY(), skc::bg.withAlpha (0.55f * k),
                                                 0.0f, 0.0f, true));
        g.fillRect (b);
    }

    // readouts
    g.setColour (skc::text);
    g.setFont (skc::title (16.0f));
    g.drawText ((depthShown < 10.0f ? juce::String (depthShown, 1) : juce::String (juce::roundToInt (depthShown))) + " m", juce::Rectangle<float> (fieldR - 120.0f, sy + 6.0f, 108.0f, 22.0f),
                juce::Justification::centredRight, false);
    g.setColour (skc::dim);
    g.setFont (skc::sans (9.5f, true));
    if (haveView && view.creature > 0)
        g.drawText (juce::String (kCreatures[view.creature]).toUpperCase() + "  " + juce::String (juce::roundToInt (view.creatureDist)) + " m"
                        + (view.encMode == 2 ? juce::String ("  -  ") + kStages[view.stage] : juce::String()),
                    juce::Rectangle<float> (fieldR - 220.0f, sy + 28.0f, 208.0f, 12.0f), juce::Justification::centredRight, false);
    g.drawText (juce::String (kSpaces[space]).toUpperCase(), juce::Rectangle<float> (fieldR - 220.0f, floorY() + 5.0f, 208.0f, 12.0f),
                juce::Justification::centredRight, false);
    infoBox (g, { fieldL + 8.0f, 4.0f, 270.0f, 20.0f }, "Drag up/down: dive  -  sideways: creature distance", false);
    endClip (g);
}

void LeviMap::mouseDown (const juce::MouseEvent& e)
{
    dragging = e.position.x >= fieldL && e.position.x <= fieldR;
    if (! dragging) return;
    dragStart = e.position;
    dragBegin (pDepth, pCreatureDist);
    dragSet (pDepth, depthForY (e.position.y));
}

void LeviMap::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    dragSet (pDepth, depthForY (e.position.y));
    dragSet (pCreatureDist, dragH0 * std::pow (2.0f, (e.position.x - dragStart.x) / 120.0f));
}

void LeviMap::mouseUp (const juce::MouseEvent&) { if (dragging) dragEnd(); dragging = false; }
void LeviMap::mouseDoubleClick (const juce::MouseEvent& e) { if (e.position.x >= fieldL && e.position.x <= fieldR) resetParams ({ pDepth, pCreatureDist }); }

//==============================================================================
LeviathanEditor::LeviathanEditor (LeviathanProcessor& p)
    : Editor (p, { "Levia", "than", "one sound below the surface",
                   "LEVIATHAN", "UNDERWATER WORLD", { "SEA" }, sk::ui::Emblem::tentacle, 3, "BOOK II", 2 }),
      typed (p), map (p)
{
    setMap (map);

    // ---- the plate (860 x 212): the sea in the middle; Space and the whale's call on the left, Creature and its calls on the right
    auto list = [this] (int param, int cols, juce::Rectangle<int> r)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, param, cols);
        cg->setListStyle (true);
        plate (std::move (cg), r);
    };
    auto pbutton = [this] (const juce::String& text, std::function<void()> fn, juce::Rectangle<int> r)
    {
        auto b = std::make_unique<sk::ui::TextButton> (text);
        b->onClick = std::move (fn);
        plate (std::move (b), r);
    };
    plate (std::make_unique<Caption> ("SPACE"), { 18, 6, 150, 18 });
    list (pSpace, 1, { 14, 24, 164, 125 });
    plate (std::make_unique<Caption> ("CREATURE"), { 690, 6, 130, 18 });
    list (pCreature, 1, { 686, 24, 164, 125 });
    pbutton ("CALL IT", [this] { typed.sendCommand (cmdCall); }, { 686, 154, 79, 24 });
    pbutton ("SUMMON",  [this] { typed.sendCommand (cmdRise); }, { 771, 154, 79, 24 });
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("More: headphones (binaural), LFE send, lock randomness and RESEED.");
        gear->onClick = [this] { openExtras(); };
        gearButton = plate (std::move (gear), { 830, 5, 22, 22 });
    }

    // ---- the row of five cards (dial = diameter + 53 from the 78 px header and picture; rows 33; the card's foot starts at 262)
    constexpr int d = 46;
    auto limited = [] (sk::ui::Note* n) { if (n != nullptr) n->setBounds (n->getBounds().withBottom (juce::jmin (n->getBottom(), 258))); };
    auto art = [this] (void (*f) (juce::Graphics&, juce::Rectangle<float>, LeviathanProcessor&))
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, f] (juce::Graphics& g, juce::Rectangle<float> box) { f (g, box, typed); });
    };

    wideCard (0, "THE DIVE", "how far under", art (artDive));
    dial (0, pSubmerge, "Submerge", d);
    row (0, pDepth);
    row (0, pPressure, "Pressure");

    wideCard (0, "THE WATER", "what it does to you", art (artWater));
    dial (0, pMuffle, "Muffle", d);
    row (0, pTail);
    limited (note (0, "The place it rings in is chosen on the left.", 3));

    wideCard (0, "THE SONG", "far-off voices", art (artSong));
    dial (0, pWhale, "Whales", d);
    button (0, "CALL A WHALE", [this] { typed.sendCommand (cmdWhale); });
    button (0, "PING", [this] { typed.sendCommand (cmdPing); });

    wideCard (0, "THE BEAST", "what answers", art (artBeast));
    dial (0, pCreatureLevel, "Creature", d);
    row (0, pCreatureDist, "Distance");
    limited (note (0, "Which one, and calling it up, on the right.", 3));

    wideCard (0, "THE SEAL", "what leaves", art (artSeal));
    dial (0, pWidth, "Width", d);
    row (0, pDry);
    row (0, pCeiling);

    finish();
}

void LeviathanEditor::openExtras()
{
    if (gearButton == nullptr) return;
    juce::CallOutBox::launchAsynchronously (std::make_unique<ExtrasPanel> (typed), gearButton->getBounds(), this);
}

void LeviathanEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("DEPTH");  values.add (fmt (pDepth));
    labels.add ("SPACE");  values.add (fmt (pSpace));
    rightLabel = "CREATURE";
    rightValue = fmt (pCreature);
}
