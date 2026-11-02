#pragma once

// Shared bits for Gauntlet's four rituals: the game interface, sparks and
// ripples, whispers, and line-drawn sigils in the Warband style.

#include "GauntletProcessor.h"
#include "SkUI.h"
#include <vector>
#include <functional>

namespace gk
{
    using P = juce::Point<float>;
    using R = juce::Rectangle<float>;
    constexpr float pi = juce::MathConstants<float>::pi;
    constexpr float twoPi = juce::MathConstants<float>::twoPi;

    inline juce::Font titleFont (float h) { return grimoire::on() ? grimoire::display (h) : skc::title (h * 0.78f); }
    inline juce::Font bodyFont (float h, bool bold = false) { return grimoire::on() ? grimoire::body (h, bold) : skc::sans (h - 1.5f, bold); }
    inline juce::Font italicFont (float h) { return grimoire::on() ? grimoire::italic (h) : skc::sans (h - 2.0f); }

    inline float clamp01 (float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
    inline float easeOut (float t) { t = clamp01 (t); return 1.0f - (1.0f - t) * (1.0f - t); }
    inline float approach (float v, float target, float rate, float dt) { return v + (target - v) * (1.0f - std::exp (-rate * dt)); }

    inline void softGlow (juce::Graphics& g, P c, float r, juce::Colour col, float alpha)
    {
        if (alpha <= 0.002f || r <= 0.5f) return;
        g.setGradientFill (juce::ColourGradient (col.withAlpha (juce::jlimit (0.0f, 1.0f, alpha)), c.x, c.y, col.withAlpha (0.0f), c.x + r, c.y, true));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    }

    inline void dashedCircle (juce::Graphics& g, P c, float r, juce::Colour col, float dash = 4.0f, float gap = 5.0f, float th = 1.0f)
    {
        juce::Path arc, dashed;
        arc.addCentredArc (c.x, c.y, r, r, 0.0f, 0.0f, twoPi, true);
        const float d[] = { dash, gap };
        juce::PathStrokeType (th).createDashedStroke (dashed, arc, d, 2);
        g.setColour (col);
        g.fillPath (dashed);
    }

    // Five sigils (also used by the brazier's offerings): ember, bone, frost, venom, moss.
    inline void sigil (juce::Graphics& g, int i, P c, float s, juce::Colour col, float th = 1.4f)
    {
        juce::Path p;
        switch (i)
        {
            case 0:   // ember: a rising flame-rune
                p.startNewSubPath (c.x - s * 0.4f, c.y + s * 0.45f); p.lineTo (c.x, c.y - s * 0.5f); p.lineTo (c.x + s * 0.4f, c.y + s * 0.45f);
                p.startNewSubPath (c.x - s * 0.18f, c.y + s * 0.05f); p.lineTo (c.x + s * 0.18f, c.y + s * 0.05f);
                break;
            case 1:   // bone: crossed
                p.startNewSubPath (c.x - s * 0.42f, c.y - s * 0.42f); p.lineTo (c.x + s * 0.42f, c.y + s * 0.42f);
                p.startNewSubPath (c.x + s * 0.42f, c.y - s * 0.42f); p.lineTo (c.x - s * 0.42f, c.y + s * 0.42f);
                p.addEllipse (c.x - s * 0.12f, c.y - s * 0.12f, s * 0.24f, s * 0.24f);
                break;
            case 2:   // frost: six spokes
                for (int k = 0; k < 3; ++k)
                {
                    const float a = (float) k * pi / 3.0f;
                    p.startNewSubPath (c.x - std::cos (a) * s * 0.48f, c.y - std::sin (a) * s * 0.48f);
                    p.lineTo (c.x + std::cos (a) * s * 0.48f, c.y + std::sin (a) * s * 0.48f);
                }
                break;
            case 3:   // venom: an eye with a drop
                p.startNewSubPath (c.x - s * 0.48f, c.y);
                p.quadraticTo (c.x, c.y - s * 0.45f, c.x + s * 0.48f, c.y);
                p.quadraticTo (c.x, c.y + s * 0.45f, c.x - s * 0.48f, c.y);
                p.addEllipse (c.x - s * 0.1f, c.y - s * 0.1f, s * 0.2f, s * 0.2f);
                break;
            default:  // moss: a branching root
                p.startNewSubPath (c.x, c.y + s * 0.5f); p.lineTo (c.x, c.y - s * 0.5f);
                p.startNewSubPath (c.x, c.y); p.lineTo (c.x - s * 0.35f, c.y - s * 0.32f);
                p.startNewSubPath (c.x, c.y + s * 0.2f); p.lineTo (c.x + s * 0.35f, c.y - s * 0.12f);
                break;
        }
        g.setColour (col);
        g.strokePath (p, juce::PathStrokeType (th, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
    }

    //==========================================================================
    // Sparks, ripples and small marks.
    class Fx
    {
    public:
        struct Particle { P p, v; float life = 0, maxLife = 1, size = 2; juce::Colour c; bool ring = false; };

        void update (float dt)
        {
            for (auto& q : parts) { q.life -= dt; q.p += q.v * dt; q.v *= std::exp (-2.0f * dt); }
            parts.erase (std::remove_if (parts.begin(), parts.end(), [] (const Particle& q) { return q.life <= 0.0f; }), parts.end());
        }

        void burst (P at, int n, juce::Colour c, float speed, float life = 0.6f, float size = 1.6f)
        {
            for (int i = 0; i < n && parts.size() < 400; ++i)
            {
                const float a = rnd.nextFloat() * twoPi, s = speed * (0.3f + 0.7f * rnd.nextFloat());
                Particle q;
                q.p = at; q.v = { std::cos (a) * s, std::sin (a) * s };
                q.life = q.maxLife = life * (0.6f + 0.6f * rnd.nextFloat());
                q.size = size; q.c = c;
                parts.push_back (q);
            }
        }

        void ripple (P at, juce::Colour c, float size = 24.0f, float life = 0.7f)
        {
            Particle q;
            q.p = at; q.ring = true; q.size = size; q.life = q.maxLife = life; q.c = c;
            parts.push_back (q);
        }

        void paint (juce::Graphics& g) const
        {
            for (const auto& q : parts)
            {
                const float u = juce::jlimit (0.0f, 1.0f, q.life / q.maxLife);
                if (q.ring)
                {
                    const float r = q.size * (1.0f - u * 0.8f);
                    g.setColour (q.c.withAlpha (0.6f * u));
                    g.drawEllipse (q.p.x - r, q.p.y - r, r * 2.0f, r * 2.0f, 1.0f);
                }
                else
                {
                    g.setColour (q.c.withAlpha (u));
                    g.fillRect (q.p.x - q.size * 0.5f, q.p.y - q.size * 0.5f, q.size, q.size);
                }
            }
        }

        std::vector<Particle> parts;
        juce::Random rnd;
    };

    //==========================================================================
    struct Host
    {
        GauntletProcessor& proc;
        const gnt::Dsp::View& view;
        bool& haveView;
        float param (int i) const { return proc.getParam (i); }
        void send (int type, float a = 0.0f, float b = 0.0f, float c = 0.0f) const { proc.postEvent (type, a, b, c); }
    };

    class Game
    {
    public:
        explicit Game (Host& h) : host (h) {}
        virtual ~Game() = default;

        virtual juce::String title() const = 0;
        virtual juce::String status() const { return {}; }
        virtual juce::String hint() const { return {}; }
        virtual void update (float dt) = 0;
        virtual void paint (juce::Graphics& g) = 0;          // in field coordinates (0, 0, W, H)
        virtual void down (P, const juce::ModifierKeys&) {}
        virtual void drag (P) {}
        virtual void up (P) {}
        virtual void move (P) {}
        virtual void action() {}                             // space bar
        virtual void rest() {}                               // you left this ritual: stop
        virtual juce::MouseCursor cursorAt (P) const { return juce::MouseCursor::CrosshairCursor; }

        // a word from the dark, faded in at the top of the field
        void whisper (const juce::String& w) { whisperText = w; whisperT = 0.0f; }
        virtual float whisperY() const { return 40.0f; }

        void tickCommon (float dt) { t += dt; whisperT += dt; fx.update (dt); }

        void paintWhisper (juce::Graphics& g) const
        {
            if (whisperText.isEmpty() || whisperT > 2.4f) return;
            const float a = std::min (1.0f, whisperT * 3.0f) * std::min (1.0f, (2.4f - whisperT) * 1.5f);
            g.setColour (skc::rust.brighter (0.2f).withAlpha (a));
            g.setFont (italicFont (20.0f));
            g.drawText (whisperText, R (0.0f, whisperY(), W, 28.0f), juce::Justification::centred, false);
        }

        // a thin labelled meter in a corner (the HUD carved into the field)
        static void meter (juce::Graphics& g, R r, const juce::String& label, float v, juce::Colour c)
        {
            g.setColour (skc::dim);
            g.setFont (bodyFont (10.5f));
            g.drawText (label.toUpperCase(), r.withHeight (12.0f), juce::Justification::centredLeft, false);
            const R bar (r.getX(), r.getY() + 15.0f, r.getWidth(), 6.0f);
            g.setColour (skc::bg);
            g.fillRect (bar);
            g.setColour (skc::border);
            g.drawRect (bar, 1.0f);
            g.setColour (c);
            g.fillRect (bar.reduced (1.0f).withWidth ((bar.getWidth() - 2.0f) * clamp01 (v)));
        }

        static constexpr float W = 520.0f, H = 312.0f;
        Fx fx;
        float t = 0.0f;
        bool mouseIsDown = false;
        P mouse;

    protected:
        Host& host;
        juce::Random rnd;
        juce::String whisperText;
        float whisperT = 9.0f;
    };
}
