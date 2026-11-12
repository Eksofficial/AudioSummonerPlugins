// Conjure's editor, on the shared Hand frame (sk::ui::Editor, frame 2, Book II, wide page): the kit's header, preset bar,
// tab strip, cards, ring knobs and hairline sliders. Five tabs, ten views:
//   SUMMON   event, era, mode, the seal with the six macros, the master row, Spell and Rune codes, Hum-to-sound
//   SOUND    Layers (four layers, filter, four FX, your Feed sample) | Vary (variation, takes, holding, repeat, audio trigger) | Evolve
//   CHAIN    Chain (up to five follow-up sounds, or one chain per kit key) | Rack (your own Summoner FX)
//   CONTROL  Lanes (the eight RTPC lanes and their routes) | Mods (two LFOs, eight mods) | Switches
//   RENDER   batch, ladder, seamless loop and switch renders to WAV
// A permanent row at the foot of every tab: PLAY, STOP (stops everything, loops included), LOOP, PANIC and the keyboard.
// 900 x 624 like the other plugins; the window is made by sk::ui::makeEditor.

#include "ConjureProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>   // loading a file for the Feed generator
#include "Grimoire.h"
#include "SkUI.h"
#include "SkSigilUI.h"
#include "ConjureRune.h"
#include "ConjureEvolve.h"
#include "ConjureRender.h"
#include "ConjureRtpc.h"
#include "ConjureHum.h"
#include <thread>

using namespace conjure;
namespace gc = grimoire::col;
namespace ui = sk::ui;

namespace
{
    enum View { pgSummon = 0, pgLayers, pgVary, pgEvolve, pgChain, pgRtpc, pgMod, pgSwitch, pgRack, pgRender, kViews };

    namespace skin
    {
        inline juce::Colour accent = gc::ember;      // the seal only: follows the Magic macro (gold <- ember -> violet)
        inline void setAccent (float magic)
        {
            accent = magic >= 0.0f ? gc::ember.interpolatedWith (juce::Colour (0xffa078ff), magic * 0.7f)
                                   : gc::ember.interpolatedWith (juce::Colour (0xffd9a84a), -magic * 0.8f);
        }
        inline juce::Font cap (float h, float kern = 0.1f) { return grimoire::display (h).withExtraKerningFactor (kern); }
    }

    inline juce::String valueText (float v, int decimals, const juce::String& unit, bool signedShow)
    {
        juce::String s (v, decimals);
        if (signedShow && v > 0.04f) s = "+" + s;
        if (unit.isEmpty()) return s;
        return s + (unit[0] == '%' ? juce::String (" %") : " " + unit);
    }

    //==========================================================================
    // Text on a page: help lines, captions, the last hit's numbers.
    class TextBlock : public juce::Component
    {
    public:
        juce::String text;
        bool centred = false, plain = false;
        TextBlock() { setInterceptsMouseClicks (false, false); }
        void set (const juce::String& t) { if (t != text) { text = t; repaint(); } }
        void paint (juce::Graphics& g) override
        {
            g.setColour (skc::dim);
            g.setFont (plain ? skc::sans (11.5f) : grimoire::italic (13.0f));
            g.drawFittedText (text, getLocalBounds(), centred ? juce::Justification::centred : juce::Justification::topLeft, 6, 0.9f);
        }
    };

    //==========================================================================
    // The ten events as a list with a small glyph each. Click one to load its first preset.
    class EventCards : public juce::Component
    {
    public:
        std::function<int()> current;
        std::function<void (int)> pick;

        void paint (juce::Graphics& g) override
        {
            static const char* const names[10] = { "Hit", "Pickup", "Cast", "Creature", "UI", "Door", "Explosion", "Whoosh", "Power-up", "Fail" };
            const int cur = current ? current() : -1;
            for (int i = 0; i < 10; ++i)
            {
                const auto r = rowRect (i);
                const bool sel = i == cur, hov = i == hover;
                g.setColour (sel ? skc::brass : skc::panel);
                g.fillRoundedRectangle (r, 1.5f);
                g.setColour (sel ? skc::brass : (hov ? skc::dim : skc::border));
                g.drawRoundedRectangle (r, 1.5f, 1.0f);
                glyph (g, i, r.getX() + 15.0f, r.getCentreY(), sel ? skc::bg : (hov ? skc::text : skc::dim));
                g.setColour (sel ? skc::bg : skc::text);
                g.setFont (grimoire::display (13.0f));
                g.drawText (names[i], r.withTrimmedLeft (32.0f), juce::Justification::centredLeft, false);
            }
        }
        void mouseMove (const juce::MouseEvent& e) override { const int i = indexAt (e.position); if (i != hover) { hover = i; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override { const int i = indexAt (e.position); if (i >= 0 && pick) pick (i); }

    private:
        int hover = -1;
        juce::Rectangle<float> rowRect (int i) const { return { 0.0f, (float) i * 23.0f, (float) getWidth(), 21.0f }; }
        int indexAt (juce::Point<float> p) const { for (int i = 0; i < 10; ++i) if (rowRect (i).contains (p)) return i; return -1; }
        static void glyph (juce::Graphics& g, int i, float x, float y, juce::Colour c)
        {
            juce::Path p;
            auto star = [&] (int pts, float r1, float r2) { for (int k = 0; k < pts; ++k) { const float a = (float) k / (float) pts * juce::MathConstants<float>::twoPi, r = k % 2 ? r2 : r1;
                                                                 if (k == 0) p.startNewSubPath (x + std::cos (a) * r, y + std::sin (a) * r); else p.lineTo (x + std::cos (a) * r, y + std::sin (a) * r); } p.closeSubPath(); };
            switch (i)
            {
                case 0: star (8, 11.0f, 5.0f); break;
                case 1: p.addEllipse (x - 9.0f, y - 9.0f, 18.0f, 18.0f); p.addEllipse (x - 4.5f, y - 4.5f, 9.0f, 9.0f); break;
                case 2: for (int k = 0; k < 4; ++k) { const float a = (float) k / 4.0f * juce::MathConstants<float>::twoPi; p.startNewSubPath (x, y); p.lineTo (x + std::cos (a) * 11.0f, y + std::sin (a) * 11.0f); }
                        p.addEllipse (x - 4.0f, y - 4.0f, 8.0f, 8.0f); break;
                case 3: for (int k = -1; k <= 1; ++k) { p.startNewSubPath (x + (float) k * 6.0f - 3.0f, y - 10.0f); p.quadraticTo (x + (float) k * 6.0f + 4.0f, y, x + (float) k * 6.0f - 1.0f, y + 10.0f); } break;
                case 4: p.addRectangle (x - 9.0f, y - 7.0f, 18.0f, 14.0f); p.addTriangle (x - 3.0f, y - 1.0f, x + 3.0f, y + 5.0f, x + 4.0f, y - 3.0f); break;
                case 5: p.startNewSubPath (x - 7.0f, y + 10.0f); p.lineTo (x - 7.0f, y - 4.0f); p.addCentredArc (x, y - 4.0f, 7.0f, 7.0f, 0.0f, -juce::MathConstants<float>::halfPi * 2.0f, 0.0f);
                        p.lineTo (x + 7.0f, y + 10.0f); p.closeSubPath(); break;
                case 6: star (14, 11.0f, 4.0f); break;
                case 7: for (int k = -1; k <= 1; ++k) { p.startNewSubPath (x - 11.0f, y + (float) k * 5.0f); p.cubicTo (x - 3.0f, y + (float) k * 5.0f - 6.0f, x + 3.0f, y + (float) k * 5.0f + 6.0f, x + 11.0f, y + (float) k * 5.0f); } break;
                case 8: p.startNewSubPath (x, y + 10.0f); p.lineTo (x, y - 9.0f); p.startNewSubPath (x - 7.0f, y - 2.0f); p.lineTo (x, y - 10.0f); p.lineTo (x + 7.0f, y - 2.0f); break;
                default: p.startNewSubPath (x - 8.0f, y - 8.0f); p.lineTo (x + 8.0f, y + 8.0f); p.startNewSubPath (x + 8.0f, y - 8.0f); p.lineTo (x - 8.0f, y + 8.0f); break;
            }
            g.setColour (c);
            g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                          juce::AffineTransform::scale (0.62f, 0.62f, x, y));
        }
    };

    //==========================================================================
    // The seal: the SUMMON button at the centre of a ring that draws each hit as it sweeps round. Drawn in its own units
    // (centre at 0, 0) and scaled to fit the component.
    class Seal : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        static constexpr float cx = 0.0f, cy = 0.0f;
        std::function<float (int)> macro;                               // -1..1 (Weight, Sparkle, Grit, Size, Decay, Magic)
        std::function<void()> onDown, onUp;
        const Dsp::View* view = nullptr;
        const bool* haveView = nullptr;
        bool loopOn = false;

        Seal() { startTimerHz (30); setTooltip ("SUMMON: play the sound with the root key. A Loop sound latches: the next click stops it (STOP below always does)."); }
        ~Seal() override { stopTimer(); }

        float scaleK() const { return juce::jmax (0.1f, (float) getHeight() / 380.0f); }
        bool hitTest (int x, int y) override { const float k = scaleK(); return std::hypot (((float) x - (float) getWidth() * 0.5f) / k, ((float) y - (float) getHeight() * 0.5f) / k) <= 76.0f; }
        void mouseEnter (const juce::MouseEvent&) override { hover = true; }
        void mouseExit (const juce::MouseEvent&) override { hover = false; }
        void mouseDown (const juce::MouseEvent&) override { down = true; press = 1.0f; if (onDown) onDown(); }
        void mouseUp (const juce::MouseEvent&) override { down = false; if (onUp) onUp(); }

        void paint (juce::Graphics& g) override
        {
            const float k = scaleK();
            g.addTransform (juce::AffineTransform::scale (k).translated ((float) getWidth() * 0.5f, (float) getHeight() * 0.5f));
            const auto acc = skin::accent;
            const float w = m (0), spark = m (1), grit = m (2), size = m (3), dec = m (4);
            const bool anim = sk::motion::on();
            const juce::Point<float> c (cx, cy);
            const float R = 118.0f + w * 10.0f;
            const float life = loopOn ? 1.0f : (hitting ? std::exp (-age / (0.7f + (dec + 1.0f) * 1.3f)) : 0.0f);
            juce::ignoreUnused (spark);

            // glow behind everything
            {
                const float rad = 300.0f + size * 70.0f;
                g.setGradientFill (juce::ColourGradient (acc.withAlpha (0.10f + 0.26f * life), c, acc.withAlpha (0.0f), c.translated (rad, 0.0f), true));
                g.fillEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f);
            }

            // rings: ticks, a dashed ring turning the other way, the seal's edge, a pentagram
            const float rot = anim ? time * 0.05f * (1.0f + juce::jmax (0.0f, m (5)) * 1.5f) : 0.0f, Rt = R + 26.0f + size * 8.0f;
            for (int i = 0; i < 96; ++i)
            {
                const float a = (float) i / 96.0f * juce::MathConstants<float>::twoPi + rot;
                const bool lng = i % 8 == 0, mid = i % 4 == 0;
                const float r2 = Rt + (lng ? 11.0f : mid ? 7.0f : 4.0f);
                g.setColour (gc::bone.withAlpha (lng ? 0.85f : mid ? 0.45f : 0.28f));
                g.drawLine (c.x + std::cos (a) * Rt, c.y + std::sin (a) * Rt, c.x + std::cos (a) * r2, c.y + std::sin (a) * r2, lng ? 1.4f : 1.0f);
            }
            {
                juce::Path ring, dashed;
                ring.addEllipse (c.x - (R + 12.0f), c.y - (R + 12.0f), (R + 12.0f) * 2.0f, (R + 12.0f) * 2.0f);
                ring.applyTransform (juce::AffineTransform::rotation (-rot * 1.6f, c.x, c.y));
                const float dashes[] = { 2.0f, 9.0f };
                juce::PathStrokeType (1.2f).createDashedStroke (dashed, ring, dashes, 2);
                g.setColour (acc.withAlpha (0.55f));
                g.fillPath (dashed);
                g.setColour (gc::bone.withAlpha (0.7f));
                g.drawEllipse (c.x - (R + 3.0f), c.y - (R + 3.0f), (R + 3.0f) * 2.0f, (R + 3.0f) * 2.0f, 1.3f);
                juce::Path pent;
                for (int i = 0; i <= 5; ++i)
                {
                    const float a = (float) ((i * 2) % 5) / 5.0f * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::halfPi - (anim ? time * 0.03f : 0.0f), r = R - 12.0f;
                    if (i == 0) pent.startNewSubPath (c.x + std::cos (a) * r, c.y + std::sin (a) * r); else pent.lineTo (c.x + std::cos (a) * r, c.y + std::sin (a) * r);
                }
                g.setColour (gc::bone.withAlpha (0.22f + 0.3f * life));
                g.strokePath (pent, juce::PathStrokeType (1.0f));
                g.drawEllipse (c.x - (R - 12.0f), c.y - (R - 12.0f), (R - 12.0f) * 2.0f, (R - 12.0f) * 2.0f, 1.0f);
            }

            // the last hit, round the ring: time runs clockwise from the top
            {
                constexpr int N = 240;
                float peak = 0.0f;
                int used = 8;     // the ring spans the sound itself: up to its last audible bin
                const bool have = haveView != nullptr && *haveView && view != nullptr;
                if (have)
                {
                    for (int i = 0; i < kWaveBins; ++i) peak = juce::jmax (peak, std::sqrt (view->wave[i]));
                    for (int i = kWaveBins - 1; i >= 0; --i) if (std::sqrt (view->wave[i]) > peak * 0.04f) { used = juce::jmax (8, i + 2); break; }
                    used = juce::jmin (used, kWaveBins);
                }
                const bool real = have && peak > 0.003f;
                const float shown = real ? juce::jmax (life, 0.25f) : 0.0f;
                const float prog = hitting && anim ? juce::jlimit (0.0f, 1.0f, age / 0.45f) : 1.0f;
                const float scale = 52.0f * (1.0f + w * 0.5f) * (1.0f + size * 0.25f);
                const float idle = anim ? 0.5f + 0.5f * std::sin (time * 1.3f) : 0.5f;
                juce::Path outer, inner;
                for (int i = 0; i <= N; ++i)
                {
                    const int k = i % N;
                    const float x = (float) i / (float) N, a = -juce::MathConstants<float>::halfPi + x * juce::MathConstants<float>::twoPi;
                    float amp;
                    if (real)
                    {
                        const float fp = x * (float) (used - 1);
                        const int i0 = juce::jlimit (0, used - 1, (int) fp), i1 = juce::jmin (used - 1, i0 + 1);
                        const float v = juce::jmap (fp - (float) i0, std::sqrt (view->wave[i0]), std::sqrt (view->wave[i1])) / peak;
                        amp = x <= prog ? v * (0.86f + 0.14f * std::sin ((float) k * 0.9f + 1.7f)) * shown : 0.0f;
                    }
                    else amp = (0.05f + 0.04f * std::sin (x * 40.0f + (anim ? time * 1.5f : 0.0f))) * (0.6f + idle * 0.4f);
                    float j = 0.0f;
                    if (real && grit > 0.0f) { float s = std::sin ((float) k * 12.9898f + (anim ? time * 9.0f : 0.0f)) * 43758.5453f; s -= std::floor (s); j = (s - 0.5f) * grit * 9.0f * amp; }
                    const float ro = R + 3.0f + amp * scale + j, ri = R - 6.0f - amp * 20.0f * (1.0f + w * 0.4f);
                    const juce::Point<float> po (c.x + std::cos (a) * ro, c.y + std::sin (a) * ro), pi (c.x + std::cos (a) * ri, c.y + std::sin (a) * ri);
                    if (i == 0) { outer.startNewSubPath (po); inner.startNewSubPath (pi); } else { outer.lineTo (po); inner.lineTo (pi); }
                }
                outer.closeSubPath();
                juce::ColourGradient gr (acc.withAlpha (0.0f), c, acc.withAlpha (0.0f), c.translated (R + scale, 0.0f), true);
                gr.addColour ((double) (R / (R + scale)), acc.withAlpha (0.55f * juce::jmax (shown, 0.25f)));
                gr.addColour (1.0, gc::emberHi.withAlpha (0.05f));
                g.setGradientFill (gr);
                g.fillPath (outer);
                g.setColour (acc.withAlpha (0.18f + 0.2f * life));
                g.strokePath (outer, juce::PathStrokeType (5.0f));                     // a soft glow under the line
                g.setColour (acc.interpolatedWith (gc::fg, 0.35f).withAlpha (real ? 0.95f : 0.5f));
                g.strokePath (outer, juce::PathStrokeType (1.5f));
                g.setColour (acc.withAlpha (0.45f));
                g.strokePath (inner, juce::PathStrokeType (1.0f));
            }

            // embers
            for (const auto& p : parts)
            {
                const float k = 1.0f - p.life / p.max, al = (p.burst ? 0.9f : 0.5f) * k * (0.6f + 0.4f * std::sin (p.life * 9.0f + p.x));
                if (al <= 0.01f) continue;
                const float rr = p.size * (0.6f + k * 0.6f);
                g.setColour ((p.burst ? acc.interpolatedWith (gc::fg, 0.3f) : acc).withAlpha (al * 0.2f));
                g.fillEllipse (p.x - rr * 3.2f, p.y - rr * 3.2f, rr * 6.4f, rr * 6.4f);
                g.setColour ((p.burst ? acc.interpolatedWith (gc::fg, 0.3f) : acc).withAlpha (al));
                g.fillEllipse (p.x - rr, p.y - rr, rr * 2.0f, rr * 2.0f);
            }

            // the button
            const float br = anim ? std::sin (time * 1.8f) * 0.5f + 0.5f : 0.0f;
            const float sr = (70.0f + (hover ? 2.0f : 0.0f) + br * 1.5f) * (1.0f - 0.05f * press);
            for (int k = 4; k >= 1; --k)
            {
                g.setColour (acc.withAlpha (0.07f * (float) (5 - k) * (0.8f + 0.3f * br + 0.8f * press + 0.6f * life)));
                g.fillEllipse (c.x - sr - 3.0f - (float) k * 5.0f, c.y - sr - 3.0f - (float) k * 5.0f, (sr + 3.0f + (float) k * 5.0f) * 2.0f, (sr + 3.0f + (float) k * 5.0f) * 2.0f);
            }
            juce::ColourGradient bg (gc::emberHi.interpolatedWith (gc::fg, 0.25f * press), c.x - 14.0f, c.y - 18.0f, acc.interpolatedWith (juce::Colour (0xff140806), 0.6f), c.x + sr * 0.9f, c.y + sr * 0.9f, true);
            bg.addColour (0.55, acc);
            g.setGradientFill (bg);
            g.fillEllipse (c.x - sr, c.y - sr, sr * 2.0f, sr * 2.0f);
            g.setColour (gc::bone);
            g.drawEllipse (c.x - sr - 3.0f, c.y - sr - 3.0f, (sr + 3.0f) * 2.0f, (sr + 3.0f) * 2.0f, 1.8f);
            g.setColour (juce::Colour (0x59ffe1be));
            g.drawEllipse (c.x - sr + 6.0f, c.y - sr + 6.0f, (sr - 6.0f) * 2.0f, (sr - 6.0f) * 2.0f, 1.0f);
            const auto tf = skin::cap (27.0f, 0.12f);
            g.setFont (tf);
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.drawText ("SUMMON", juce::Rectangle<float> (c.x - 80.0f, c.y - 16.0f, 160.0f, 34.0f), juce::Justification::centred, false);
            g.setColour (juce::Colour (0xfffff0dc));
            g.drawText ("SUMMON", juce::Rectangle<float> (c.x - 80.0f, c.y - 17.0f, 160.0f, 34.0f), juce::Justification::centred, false);
        }

    private:
        struct P { float x, y, vx, vy, life, max, size; bool burst; };
        std::vector<P> parts;
        juce::Random rnd { 11 };
        float time = 0.0f, age = 0.0f, press = 0.0f, idleAcc = 0.0f;
        int lastHits = -1;
        bool hitting = false, hover = false, down = false;

        float m (int i) const { return macro ? macro (i) : 0.0f; }

        void burst()
        {
            const float spark = (m (1) + 1.0f) * 0.5f, R = 118.0f + m (0) * 10.0f + 8.0f;
            const int n = (int) (16.0f + spark * 70.0f);
            for (int i = 0; i < n; ++i)
            {
                const float a = rnd.nextFloat() * juce::MathConstants<float>::twoPi, sp = (50.0f + rnd.nextFloat() * 150.0f) * (1.0f + m (3) * 0.4f);
                parts.push_back ({ cx + std::cos (a) * R, cy + std::sin (a) * R, std::cos (a) * sp, std::sin (a) * sp - 20.0f, 0.0f, 0.8f + rnd.nextFloat() * 1.6f, 0.8f + rnd.nextFloat() * 2.0f, true });
            }
            if (parts.size() > 400) parts.erase (parts.begin(), parts.begin() + (long) (parts.size() - 400));
        }

        void timerCallback() override
        {
            constexpr float dt = 1.0f / 30.0f;
            skin::setAccent (m (5));
            if (! isShowing()) return;
            const bool anim = sk::motion::on();
            time += dt; age += dt; press = juce::jmax (0.0f, press - dt * 4.0f);
            if (view != nullptr && haveView != nullptr && *haveView)
            {
                if (lastHits >= 0 && view->hits != lastHits) { hitting = true; age = 0.0f; burst(); }
                lastHits = view->hits;
            }
            const float spark = (m (1) + 1.0f) * 0.5f;
            if (anim)
            {
                idleAcc += dt * (2.0f + spark * 8.0f);
                while (idleAcc > 1.0f)
                {
                    idleAcc -= 1.0f;
                    const float a = rnd.nextFloat() * juce::MathConstants<float>::twoPi, r = 126.0f + rnd.nextFloat() * 30.0f;
                    parts.push_back ({ cx + std::cos (a) * r, cy + std::sin (a) * r * 0.9f, (rnd.nextFloat() - 0.5f) * 12.0f, -(10.0f + rnd.nextFloat() * 22.0f), 0.0f, 2.5f + rnd.nextFloat() * 2.5f, 0.8f + rnd.nextFloat() * 1.4f, false });
                }
            }
            for (auto& p : parts)
            {
                p.life += dt;
                if (p.burst) { p.vx *= std::exp (-1.8f * dt); p.vy *= std::exp (-1.8f * dt); p.vy -= 10.0f * dt; }
                p.x += p.vx * dt; p.y += p.vy * dt;
            }
            parts.erase (std::remove_if (parts.begin(), parts.end(), [] (const P& p) { return p.life >= p.max; }), parts.end());
            repaint();
        }
    };

    //==========================================================================
    // A ring knob (the kit's: a real rotary juce::Slider, drawn by the editor's look) with its name and value below.
    class Knob : public juce::Component, public juce::TooltipClient
    {
    public:
        explicit Knob (juce::String l = {}) : label (std::move (l))
        {
            slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            slider.setMouseDragSensitivity (220);
            slider.onValueChange = [this] { if (onChange) onChange ((float) slider.getValue()); repaint(); };
            addAndMakeVisible (slider);
        }

        std::function<void (float)> onChange;
        juce::String label, help, unit;
        int decimals = 0;
        bool signedShow = false;

        void setRange (float lo, float hi, float def, float step = 0.0f, float skewCentre = 0.0f)
        {
            slider.setRange (lo, hi, step);
            if (skewCentre > lo && skewCentre < hi) slider.setSkewFactorFromMidPoint (skewCentre); else slider.setSkewFactor (1.0);
            slider.setDoubleClickReturnValue (true, def);
        }
        void setValue (float v) { slider.setValue (v, juce::dontSendNotification); repaint(); }
        float getValue() const { return (float) slider.getValue(); }
        bool isDragging() const { return slider.isMouseButtonDown(); }
        juce::String getTooltip() override { return help; }

        void resized() override { slider.setBounds (getLocalBounds().withTrimmedTop (5).withHeight (getHeight() - 38).reduced (4, 0)); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds();
            g.setColour (skc::text);
            g.setFont (grimoire::display (14.0f));
            g.drawFittedText (label, b.getX(), b.getBottom() - 32, b.getWidth(), 16, juce::Justification::centred, 1, 0.7f);
            g.setColour (skc::brass);
            g.setFont (skc::sans (10.5f, true));
            g.drawText (valueText ((float) slider.getValue(), decimals, unit, signedShow), b.getX(), b.getBottom() - 16, b.getWidth(), 14, juce::Justification::centred, false);
        }
        void mouseMove (const juce::MouseEvent& e) override { setMouseCursor (e.y >= getHeight() - 18 ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::NormalCursor); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (e.y >= getHeight() - 18 && e.mouseWasClicked())
                sk::motion::typeValue (*this, slider, label, [this] (double v) { return juce::String (v, decimals); });
        }

    private:
        juce::Slider slider;
    };

    //==========================================================================
    // A labelled row, the kit's: name, a hairline slider (a real juce::Slider), the value. Also a switch (a pill) or a
    // choice (click steps through it, right-click back) when `toggle` or `choices` is set. `stacked`: name and value above the slider.
    class Bar : public juce::Component, public juce::TooltipClient
    {
    public:
        std::function<void (float)> onChange;
        std::function<void()> onRightClick;
        juce::String label, help, unit;
        juce::StringArray choices;
        bool toggle = false, stacked = false, signedShow = false;
        int decimals = 0, labelW = 100, valueW = 58;

        Bar()
        {
            slider.setSliderStyle (juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            slider.onValueChange = [this] { value = (float) slider.getValue(); if (onChange) onChange (value); repaint(); };
            addAndMakeVisible (slider);
        }

        bool continuous() const { return ! toggle && choices.size() == 0; }
        void setRange (float lo, float hi, float def, float step = 0.0f, float skewCentre = 0.0f)
        {
            slider.setRange (lo, hi, step);
            if (skewCentre > lo && skewCentre < hi) slider.setSkewFactorFromMidPoint (skewCentre); else slider.setSkewFactor (1.0);
            slider.setDoubleClickReturnValue (true, def);
            value = juce::jlimit (lo, hi, value);
            slider.setValue (value, juce::dontSendNotification);
            slider.setVisible (continuous());
            resized();
            repaint();
        }
        void setValue (float v)
        {
            value = v;
            if (continuous()) slider.setValue (v, juce::dontSendNotification);
            repaint();
        }
        float getValue() const { return value; }
        bool isDragging() const { return slider.isMouseButtonDown(); }
        juce::String getTooltip() override { return help; }

        void resized() override
        {
            if (stacked) slider.setBounds (0, 15, getWidth(), getHeight() - 15);
            else slider.setBounds (labelW, 0, juce::jmax (10, getWidth() - labelW - valueW - 6), getHeight());
        }

        void paint (juce::Graphics& g) override
        {
            const int w = getWidth(), h = getHeight();
            g.setFont (skc::sans (11.5f));
            g.setColour (skc::dim);
            if (stacked)
            {
                g.drawText (label, 0, 0, w * 6 / 10, 15, juce::Justification::centredLeft, true);
                g.setColour (skc::text); g.setFont (skc::sans (11.5f, true));
                g.drawText (text(), w / 2, 0, w - w / 2, 15, juce::Justification::centredRight, true);
                return;
            }
            if (labelW > 0) g.drawText (label, 0, 0, labelW - 6, h, juce::Justification::centredLeft, true);
            if (continuous())
            {
                g.setColour (skc::text); g.setFont (skc::sans (11.5f, true));
                g.drawText (text(), w - valueW, 0, valueW, h, juce::Justification::centredRight, false);
            }
            else if (toggle)
            {
                const auto b = juce::Rectangle<float> ((float) w - 46.0f, ((float) h - 18.0f) * 0.5f, 46.0f, 18.0f).reduced (0.5f);
                const bool on = value > 0.5f;
                g.setColour (on ? skc::brass.withAlpha (0.35f) : skc::panel);
                g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
                g.setColour (on ? skc::brass : (hovering ? skc::dim : skc::border));
                g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.0f);
                const float d = b.getHeight() - 6.0f;
                g.setColour (on ? skc::brass : skc::dim);
                g.fillEllipse (on ? b.getRight() - 3.0f - d : b.getX() + 3.0f, b.getY() + 3.0f, d, d);
            }
            else
            {
                const auto b = juce::Rectangle<float> ((float) labelW, 1.0f, (float) (w - labelW), (float) h - 2.0f);
                g.setColour (skc::panel); g.fillRoundedRectangle (b, 1.5f);
                g.setColour (hovering ? skc::dim : skc::border); g.drawRoundedRectangle (b.reduced (0.5f), 1.5f, 1.0f);
                g.setColour (skc::text); g.setFont (skc::sans (11.5f, true));
                g.drawFittedText (text(), b.toNearestInt().reduced (4, 0), juce::Justification::centred, 1, 0.7f);
            }
        }

        void mouseEnter (const juce::MouseEvent&) override { hovering = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hovering = false; repaint(); }
        void mouseMove (const juce::MouseEvent& e) override { setMouseCursor (continuous() && ! stacked && e.x >= getWidth() - valueW ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::NormalCursor); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isRightButtonDown() && onRightClick && (continuous() || e.x < labelW)) { onRightClick(); return; }
            if (toggle) { change (value > 0.5f ? 0.0f : 1.0f); return; }
            if (choices.size() > 0)
            {
                const int n = choices.size();
                change ((float) (((int) std::lround (value) + (e.mods.isRightButtonDown() ? n - 1 : 1)) % n));
            }
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (continuous() && ! stacked && e.x >= getWidth() - valueW && e.mouseWasClicked() && ! e.mods.isRightButtonDown())
                sk::motion::typeValue (*this, slider, label, [this] (double v) { return juce::String (v, decimals); });
        }

    private:
        void change (float v) { if (v == value) return; value = v; if (onChange) onChange (v); repaint(); }
        juce::String text() const
        {
            if (toggle) return value > 0.5f ? "On" : "Off";
            if (choices.size() > 0) return choices[juce::jlimit (0, choices.size() - 1, (int) std::lround (value))];
            return valueText (value, decimals, unit, signedShow);
        }
        juce::Slider slider;
        float value = 0.0f;
        bool hovering = false;
    };

    //==========================================================================
    // The kit's button: a brass outline with the name (filled brass when on; `danger` is the alert red).
    class Btn : public juce::Component, public juce::TooltipClient
    {
    public:
        explicit Btn (juce::String t = {}, bool prim = false) : text (std::move (t)), primary (prim) {}
        std::function<void()> onClick, onDown, onUp;
        juce::String text, help;
        bool primary = false, on = false, danger = false;
        juce::String getTooltip() override { return help; }

        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat().reduced (0.5f);
            const bool lit = primary || on || down;
            const auto edge = danger ? skc::rust : skc::brass;
            if (lit) { g.setColour (down ? skc::alert : edge.withAlpha (on || primary ? 1.0f : 0.8f)); g.fillRoundedRectangle (b, 2.0f); }
            else
            {
                if (hovering) { g.setColour (edge.withAlpha (0.18f)); g.fillRoundedRectangle (b, 2.0f); }
                g.setColour (edge);
                g.drawRoundedRectangle (b, 2.0f, 1.0f);
            }
            g.setColour (lit ? skc::bg : skc::text);
            g.setFont (grimoire::display (12.5f));
            g.drawFittedText (text, b.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.8f);
        }
        void mouseEnter (const juce::MouseEvent&) override { hovering = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hovering = false; repaint(); }
        void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); if (onDown) onDown(); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            const bool was = down;
            down = false; repaint();
            if (onUp) onUp();
            if (was && onClick && getLocalBounds().contains (e.getPosition())) onClick();
        }

    private:
        bool hovering = false, down = false;
    };

    // A labelled button that opens a menu: the label, then a boxed value with a brass arrow.
    class Pick : public juce::Component, public juce::TooltipClient
    {
    public:
        explicit Pick (juce::String l = {}) : label (std::move (l)) {}
        juce::String label, help;
        std::function<juce::String()> text;
        std::function<void (juce::PopupMenu&)> build;
        std::function<void (int)> picked;
        bool dim = false;
        int labelW = -1;
        juce::String getTooltip() override { return help; }

        void paint (juce::Graphics& g) override
        {
            const int w = getWidth(), h = getHeight();
            const int lw = label.isEmpty() ? 0 : (labelW >= 0 ? labelW : juce::jmin (100, w * 4 / 10));
            if (lw > 0)
            {
                g.setColour (skc::dim); g.setFont (skc::sans (11.5f));
                g.drawText (label, 0, 0, lw - 6, h, juce::Justification::centredLeft, true);
            }
            const auto b = juce::Rectangle<float> ((float) lw, 1.0f, (float) (w - lw), (float) h - 2.0f);
            g.setColour (skc::panel); g.fillRoundedRectangle (b, 1.5f);
            g.setColour (hovering ? skc::dim : skc::border); g.drawRoundedRectangle (b.reduced (0.5f), 1.5f, 1.0f);
            g.setColour (dim ? skc::dim : skc::text); g.setFont (skc::sans (11.5f, true));
            g.drawFittedText (text ? text() : juce::String(), b.toNearestInt().reduced (6, 0).withTrimmedRight (14), juce::Justification::centredLeft, 1, 0.75f);
            juce::Path p; const float x = b.getRight() - 11.0f, y = b.getCentreY(); p.addTriangle (x - 4, y - 2, x + 4, y - 2, x, y + 3);
            g.setColour (skc::brass); g.fillPath (p);
        }
        void mouseEnter (const juce::MouseEvent&) override { hovering = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hovering = false; repaint(); }
        void mouseDown (const juce::MouseEvent&) override
        {
            if (! build) return;
            juce::PopupMenu m;
            build (m);
            juce::Component::SafePointer<Pick> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                             [safe] (int r) { if (safe != nullptr && r > 0 && safe->picked) safe->picked (r); });
        }

    private:
        bool hovering = false;
    };

    //==========================================================================
    // The mod sources as small meters (the per-hit ones show the last hit).
    class SourceMeters : public juce::Component
    {
    public:
        const Dsp::View* view = nullptr;
        void paint (juce::Graphics& g) override
        {
            if (view == nullptr) return;
            for (int i = 0; i < mSourceCount; ++i)
            {
                const auto r = juce::Rectangle<float> ((float) (i % 3) * 138.0f, (float) (i / 3) * 32.0f, 130.0f, 28.0f);
                g.setColour (skc::dim); g.setFont (skc::sans (11.5f));
                g.drawText (kModSources[i], r.withHeight (15.0f), juce::Justification::centredLeft, false);
                const auto bar = r.withTrimmedTop (18.0f).withHeight (7.0f);
                g.setColour (skc::border); g.fillRect (bar);
                const float v = juce::jlimit (-1.0f, 1.0f, view->src[i]);
                const bool both = i == mRandom || i == mLfo1 || i == mLfo2;
                const auto fill = both ? juce::Rectangle<float> (bar.getCentreX() + juce::jmin (0.0f, v) * bar.getWidth() * 0.5f, bar.getY(), std::abs (v) * bar.getWidth() * 0.5f, bar.getHeight())
                                       : bar.withWidth (juce::jmax (0.0f, v) * bar.getWidth());
                if (fill.getWidth() > 0.5f) { g.setColour (skc::brass); g.fillRect (fill); }
            }
        }
    };

    class ProgressBar : public juce::Component
    {
    public:
        const std::atomic<float>* value = nullptr;
        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced (0.5f);
            g.setColour (skc::border); g.fillRect (r);
            const float p = value != nullptr ? juce::jlimit (0.0f, 1.0f, value->load()) : 0.0f;
            g.setColour (skc::brass); g.fillRect (r.withWidth (r.getWidth() * p));
            g.setColour (skc::line); g.drawRect (r, 1.0f);
        }
    };


    //==========================================================================
    // Clickable keys. In Kit mode the sixteen kit keys are numbered; right-click one to assign it.
    class Keyboard : public juce::Component
    {
    public:
        static constexpr int low = 36, high = 84;
        std::function<void (int, int)> noteOn;
        std::function<void (int)> noteOff, context;
        bool kit = false;
        int kitLow = 36;

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            const auto acc = skc::brass;
            g.setColour (skc::bg);
            g.fillRoundedRectangle (r.expanded (2.0f, 3.0f), 6.0f);
            g.setColour (gc::bone.withAlpha (0.35f));
            g.drawRoundedRectangle (r.expanded (2.0f, 3.0f), 6.0f, 1.0f);
            const int whites = countWhites();
            const float ww = r.getWidth() / (float) whites;
            int wi = 0;
            for (int n = low; n <= high; ++n)
            {
                if (isBlack (n)) continue;
                auto k = juce::Rectangle<float> (r.getX() + (float) wi * ww, r.getY(), ww, r.getHeight());
                const bool dn = down == n, kit = inKit (n);
                g.setGradientFill (juce::ColourGradient (dn ? acc.interpolatedWith (gc::fg, 0.4f) : (kit ? juce::Colour (0xffcdb98f) : juce::Colour (0xffd9ccb0)), 0.0f, k.getY(),
                                                         dn ? acc : (kit ? juce::Colour (0xffa8946a) : juce::Colour (0xffb3a384)), 0.0f, k.getBottom(), false));
                g.fillRoundedRectangle (k.reduced (0.5f, 0.0f).withTrimmedBottom (-3.0f), 3.0f);
                if (kit)
                {
                    g.setColour (gc::ink);
                    g.setFont (grimoire::display (12.0f));
                    g.drawText (juce::String (n - kitLow + 1), k.withTrimmedTop (k.getHeight() - 17.0f), juce::Justification::centred, false);
                }
                else if (n % 12 == 0)
                {
                    g.setColour (juce::Colour (0xcc3c2819));
                    g.setFont (grimoire::body (11.0f));
                    g.drawText ("C" + juce::String (n / 12 - 1), k.withTrimmedTop (k.getHeight() - 15.0f), juce::Justification::centred, false);
                }
                ++wi;
            }
            for (int n = low; n <= high; ++n)
                if (isBlack (n))
                {
                    const auto k = blackRect (n);
                    const bool dn = down == n;
                    g.setGradientFill (juce::ColourGradient (dn ? acc : (inKit (n) ? juce::Colour (0xff6a5a40) : juce::Colour (0xff2a1a14)), 0.0f, k.getY(),
                                                             dn ? acc.withAlpha (0.7f) : juce::Colour (0xff0c0605), 0.0f, k.getBottom(), false));
                    g.fillRoundedRectangle (k, 2.5f);
                    g.setColour (juce::Colour (0x1fffe6c8));
                    g.fillRect (k.getX() + 2.0f, k.getY(), k.getWidth() - 4.0f, 3.0f);
                    if (inKit (n))
                    {
                        g.setColour (gc::fg);
                        g.setFont (grimoire::display (11.0f));
                        g.drawText (juce::String (n - kitLow + 1), k.withTrimmedTop (k.getHeight() - 15.0f), juce::Justification::centred, false);
                    }
                }
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const int n = noteAt (e.position);
            if (n < 0) return;
            if (e.mods.isRightButtonDown()) { if (context && inKit (n)) context (n - kitLow); return; }
            press (n, e.position.y);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (e.mods.isRightButtonDown()) return;
            const int n = noteAt (e.position);
            if (n != down) { release(); if (n >= 0) press (n, e.position.y); }
        }
        void mouseUp (const juce::MouseEvent&) override { release(); }

    private:
        static bool isBlack (int n) { const int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
        bool inKit (int n) const { return kit && n >= kitLow && n < kitLow + 16; }
        int countWhites() const { int c = 0; for (int n = low; n <= high; ++n) c += isBlack (n) ? 0 : 1; return c; }
        juce::Rectangle<float> blackRect (int n) const
        {
            int wi = 0;
            for (int m = low; m < n; ++m) if (! isBlack (m)) ++wi;
            const float ww = (float) getWidth() / (float) countWhites();
            return { (float) wi * ww - ww * 0.3f, 0.0f, ww * 0.6f, (float) getHeight() * 0.6f };
        }
        int noteAt (juce::Point<float> p) const
        {
            for (int n = low; n <= high; ++n)
                if (isBlack (n) && blackRect (n).contains (p)) return n;
            const float ww = (float) getWidth() / (float) countWhites();
            const int wIdx = (int) (p.x / ww);
            int wi = 0;
            for (int n = low; n <= high; ++n)
                if (! isBlack (n)) { if (wi == wIdx) return n; ++wi; }
            return -1;
        }
        void press (int n, float y)
        {
            down = n;
            const int vel = juce::jlimit (30, 127, 40 + (int) (87.0f * y / juce::jmax (1.0f, (float) getHeight())));
            if (noteOn) noteOn (n, vel);
            repaint();
        }
        void release()
        {
            if (down >= 0 && noteOff) noteOff (down);
            down = -1;
            repaint();
        }
        int down = -1;
    };

    //==========================================================================
    // One Evolve child: its loudness shape. Click to hear it; the star pins it as the second parent.
    class Tile : public juce::Component
    {
    public:
        std::array<float, 48> env {};
        bool filled = false, pinned = false, current = false;
        int index = 0;
        std::function<void (int)> onClick, onPin;

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            const auto acc = skc::brass;
            g.setGradientFill (juce::ColourGradient (current ? acc.withAlpha (0.26f) : skc::panel, 0.0f, r.getY(), current ? acc.withAlpha (0.1f) : skc::panel.darker (0.25f), 0.0f, r.getBottom(), false));
            g.fillRoundedRectangle (r, 2.0f);
            if (hovering) { g.setColour (acc.withAlpha (0.1f)); g.fillRoundedRectangle (r, 2.0f); }
            if (current) { g.setColour (acc.withAlpha (0.28f)); g.drawRoundedRectangle (r.expanded (1.5f), 3.0f, 3.0f); }
            g.setColour (current ? acc : skc::border);
            g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, current ? 1.4f : 1.0f);
            g.setColour (skc::dim);
            g.setFont (grimoire::display (13.0f));
            g.drawText (juce::String (index + 1), r.reduced (10.0f, 6.0f).withHeight (16.0f), juce::Justification::centredLeft, false);
            if (! filled) return;
            auto a = r.reduced (12.0f, 28.0f);
            const float bw = a.getWidth() / (float) env.size();
            for (size_t i = 0; i < env.size(); ++i)
            {
                const float h = juce::jlimit (0.0f, 1.0f, std::sqrt (env[i])) * a.getHeight();
                g.setColour (skc::brass.withAlpha (0.4f + 0.6f * h / juce::jmax (1.0f, a.getHeight())));
                g.fillRect (a.getX() + (float) i * bw, a.getBottom() - h, juce::jmax (1.0f, bw - 1.0f), h);
            }
            grimoire::star (g, r.getRight() - 16.0f, r.getY() + 14.0f, pinned ? 7.0f : 5.0f, pinned ? skc::alert : skc::border);
        }
        void mouseEnter (const juce::MouseEvent&) override { hovering = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hovering = false; repaint(); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! filled || ! getLocalBounds().contains (e.getPosition())) return;
            if (e.mods.isRightButtonDown() || (e.position.x > (float) getWidth() - 30.0f && e.position.y < 28.0f)) { if (onPin) onPin (index); }
            else if (onClick) onClick (index);
        }

    private:
        bool hovering = false;
    };

    //==========================================================================
    // The permanent row under every tab: PLAY, STOP, LOOP, PANIC and the keyboard.
    class Strip : public juce::Component
    {
    public:
        Keyboard keys;
        Btn play { "PLAY", true }, stop { "STOP" }, loop { "LOOP" }, panic { "PANIC" };
        std::function<void()> onPlay, onStop, onLoop, onPanic;

        Strip()
        {
            play.help  = "Audition the sound with the root key (or kit key 1). A Loop sound latches: press PLAY again, or STOP, to end it.";
            stop.help  = "Stop everything that sounds, loops included: the sounds fade out in a few milliseconds and waiting chain steps are dropped.";
            loop.help  = "Loop (latch): the sound keeps playing until you stop it (same key again, STOP, or the host stopping).";
            panic.help = "Panic: cut every voice at once and clear the reverb tail.";
            play.onClick = [this] { if (onPlay) onPlay(); };
            stop.onClick = [this] { if (onStop) onStop(); };
            loop.onClick = [this] { if (onLoop) onLoop(); };
            panic.onClick = [this] { if (onPanic) onPanic(); };
            stop.danger = true;
            for (auto* b : { &play, &stop, &loop, &panic }) addAndMakeVisible (b);
            addAndMakeVisible (keys);
        }
        void tick (bool loopParamOn, bool sounding, bool loopSounding)
        {
            if (loop.on != loopParamOn || stop.on != sounding || loopSounding != lastLoopSounding)
            {
                loop.on = loopParamOn; stop.on = sounding; lastLoopSounding = loopSounding;
                loop.text = loopSounding ? "LOOPING" : "LOOP";
                loop.repaint(); stop.repaint();
            }
        }
        void resized() override
        {
            int x = 0;
            for (auto* b : { &play, &stop, &loop, &panic }) { b->setBounds (x, 3, 62, 34); x += 66; }
            keys.setBounds (x + 8, 3, getWidth() - x - 8, 34);
        }
    private:
        bool lastLoopSounding = false;
    };

    //==========================================================================
    // All ten views. Each view is a kit Page (cards) holding its widgets; the editor's tab (and a small strip of sub-views
    // under SOUND, CHAIN and CONTROL) decides which one shows.
    class Host : public juce::Component, private juce::Timer
    {
    public:
        Strip strip;

        explicit Host (ConjureProcessor& p) : proc (p)
        {
            for (auto& v : views) addChildComponent (v);
            buildSummon();
            buildLayers();
            buildVary();
            buildEvolve();
            buildChain();
            buildRtpc();
            buildMod();
            buildSwitch();
            buildRack();
            buildRender();
            for (int i = 0; i < 3; ++i)
            {
                subBtns[i] = new Btn();
                owned.add (subBtns[i]);
                addChildComponent (subBtns[i]);
                subBtns[i]->onClick = [this, i] { subSel[tab] = i; setTab (tab); };
            }
            wireStrip();
            layoutAll();
            hideDynamic();
            setTab (0);
            startTimerHz (20);
        }

        ~Host() override
        {
            stopTimer();
            cancelRender = true;
            if (worker.joinable()) worker.join();
        }

        // the editor's tab: SUMMON, SOUND, CHAIN, CONTROL, RENDER
        void setTab (int t)
        {
            static const int tv[5][3] = { { pgSummon, -1, -1 }, { pgLayers, pgVary, pgEvolve }, { pgChain, pgRack, -1 }, { pgRtpc, pgMod, pgSwitch }, { pgRender, -1, -1 } };
            static const char* const tn[5][3] = { { "", "", "" }, { "LAYERS", "VARY", "EVOLVE" }, { "CHAIN", "RACK", "" }, { "LANES", "MODS", "SWITCHES" }, { "", "", "" } };
            tab = juce::jlimit (0, 4, t);
            int n = 0;
            for (int i = 0; i < 3; ++i) if (tv[tab][i] >= 0) ++n;
            subSel[tab] = juce::jlimit (0, juce::jmax (0, n - 1), subSel[tab]);
            for (int i = 0; i < 3; ++i)
            {
                subBtns[i]->setVisible (n > 1 && i < n);
                subBtns[i]->text = tn[tab][i];
                subBtns[i]->on = i == subSel[tab];
                subBtns[i]->repaint();
            }
            subH = n > 1 ? 32 : 0;
            showPage (tv[tab][subSel[tab]]);
        }

        void resized() override { layoutViews(); }

        void paintOverChildren (juce::Graphics& g) override
        {
            if (msg.isEmpty()) return;
            g.setFont (skc::sans (11.5f));
            const int w = juce::jmin (getWidth() - 20, 40 + (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), msg));
            const juce::Rectangle<float> r ((float) (getWidth() - w) * 0.5f, (float) getHeight() - 30.0f, (float) w, 24.0f);
            g.setColour (skc::bg.withAlpha (0.95f)); g.fillRoundedRectangle (r, 2.0f);
            g.setColour (skc::brass); g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);
            g.setColour (skc::text);
            g.drawFittedText (msg, r.toNearestInt().reduced (8, 0), juce::Justification::centred, 1, 0.8f);
        }

    private:
        //======================================================================
        template <class T, class... A>
        T* make (int pg, A&&... a)
        {
            auto* c = new T (std::forward<A> (a)...);
            owned.add (c);
            views[(size_t) pg].addAndMakeVisible (c);
            return c;
        }

        struct Bind { Knob* knob = nullptr; Bar* bar = nullptr; Pick* pick = nullptr; int param = 0; bool relabel = true; };

        void hover (const juce::String& s)      // a short message at the foot of the page
        {
            if (s.isEmpty()) return;
            msg = s; msgAge = 0; repaint();
        }

        void setParam (int i, float plain)
        {
            if (auto* p = proc.state->getParameter (params()[i].id))
            {
                const float nv = p->convertTo0to1 (plain);
                if (std::abs (p->getValue() - nv) < 1.0e-7f) return;
                p->beginChangeGesture();
                p->setValueNotifyingHost (nv);
                p->endChangeGesture();
            }
        }
        std::vector<float> allParams() const
        {
            std::vector<float> v ((size_t) kNumParams);
            for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = proc.getParam (i);
            return v;
        }
        void applyVector (const std::vector<float>& v, const std::function<bool (int)>& which)
        {
            for (int i = 0; i < kNumParams; ++i) if (which (i)) setParam (i, v[(size_t) i]);
        }
        void playNote (int ms = 250)
        {
            const bool kit = proc.getParam (pMode) > 0.5f;
            const int note = kit ? (int) std::lround (proc.getParam (pKitLow)) : (int) std::lround (proc.getParam (pRoot));
            proc.postEvent (2, (float) note, 100.0f);
            juce::Timer::callAfterDelay (ms, [this, note, safe = juce::Component::SafePointer<Host> (this)] { if (safe != nullptr) proc.postEvent (3, (float) note); });
        }
        // plays one layer alone (the Layers view)
        void playLayer (int layer, int ms = 450)
        {
            const bool kit = proc.getParam (pMode) > 0.5f;
            const int note = kit ? (int) std::lround (proc.getParam (pKitLow)) : (int) std::lround (proc.getParam (pRoot));
            proc.postEvent (41, (float) layer, (float) note);
            juce::Timer::callAfterDelay (ms, [this, note, safe = juce::Component::SafePointer<Host> (this)] { if (safe != nullptr) proc.postEvent (3, (float) note); });
        }

        // STOP: Trigger off, then the engine fades every voice out (loops included). PANIC: the same, at once, reverb cleared.
        void stopAll()  { setParam (pTrigger, 0.0f); proc.postEvent (24); }
        void panicAll() { setParam (pTrigger, 0.0f); proc.postEvent (25); }

        void wireStrip()
        {
            strip.onPlay  = [this] { playNote (400); };
            strip.onStop  = [this] { stopAll(); };
            strip.onPanic = [this] { panicAll(); hover ("Panic: every voice cut, reverb cleared."); };
            strip.onLoop  = [this] { setParam (pLoop, proc.getParam (pLoop) > 0.5f ? 0.0f : 1.0f); };
            strip.keys.noteOn = [this] (int n, int v) { proc.postEvent (2, (float) n, (float) v); };
            strip.keys.noteOff = [this] (int n) { proc.postEvent (3, (float) n); };
            strip.keys.context = [this] (int key) { keyMenu (key); };
        }

        Knob* pk (int pg, int param, const juce::String& label)
        {
            auto* k = make<Knob> (pg, label);
            const auto& inf = proc.info (param);
            k->setRange (inf.lo, inf.hi, inf.def, inf.step >= 1.0f ? 1.0f : 0.01f, inf.skewCentre);
            k->decimals = inf.decimals; k->unit = inf.unit; k->signedShow = inf.signedDisplay;
            k->help = proc.paramHelp (param);
            k->setValue (proc.getParam (param));
            const int bi = (int) binds.size();
            binds.push_back ({ k, nullptr, nullptr, param });
            k->onChange = [this, bi] (float v) { setParam (binds[(size_t) bi].param, v); };
            return k;
        }
        Bar* pb (int pg, int param, const juce::String& label)
        {
            auto* b = make<Bar> (pg);
            const auto& inf = proc.info (param);
            b->label = label;
            b->decimals = inf.decimals; b->unit = inf.unit; b->signedShow = inf.signedDisplay;
            b->setRange (inf.lo, inf.hi, inf.def, inf.step >= 1.0f ? 1.0f : 0.01f, inf.skewCentre);
            b->help = proc.paramHelp (param);
            b->setValue (proc.getParam (param));
            const int bi = (int) binds.size();
            binds.push_back ({ nullptr, b, nullptr, param });
            b->onChange = [this, bi] (float v) { setParam (binds[(size_t) bi].param, v); };
            return b;
        }
        Pick* pc (int pg, int param, const juce::String& label, bool byRole = false)
        {
            auto* p = make<Pick> (pg, label);
            const int bi = (int) binds.size();
            binds.push_back ({ nullptr, nullptr, p, param });
            p->help = proc.paramHelp (param);
            p->text = [this, bi] { const auto& inf = proc.info (binds[(size_t) bi].param); return juce::String (inf.choices[juce::jlimit (0, inf.numChoices - 1, (int) std::lround (proc.getParam (binds[(size_t) bi].param)))]); };
            p->build = [this, bi, byRole] (juce::PopupMenu& m)
            {
                const auto& inf = proc.info (binds[(size_t) bi].param);
                const int cur = (int) std::lround (proc.getParam (binds[(size_t) bi].param));
                int lastRole = -1;
                for (int i = 0; i < inf.numChoices; ++i)
                {
                    if (byRole && i > 0)
                    {
                        const int role = (int) roleOf (i);
                        if (role != lastRole) { m.addSeparator(); m.addSectionHeader (kRoles[role]); lastRole = role; }
                    }
                    m.addItem (i + 1, inf.choices[i], true, i == cur);
                }
            };
            p->picked = [this, bi] (int id) { setParam (binds[(size_t) bi].param, (float) (id - 1)); };
            return p;
        }
        Bar* pt (int pg, int param, const juce::String& label)
        {
            auto* b = make<Bar> (pg);
            b->label = label; b->toggle = true;
            b->setRange (0.0f, 1.0f, 0.0f, 1.0f);
            b->help = proc.paramHelp (param);
            const int bi = (int) binds.size();
            binds.push_back ({ nullptr, b, nullptr, param, false });
            b->onChange = [this, bi] (float v) { setParam (binds[(size_t) bi].param, v); };
            return b;
        }

        //-------------------------------------------------------------------- Summon
        void buildSummon()
        {
            seal = make<Seal> (pgSummon);
            seal->view = &lastView;
            seal->haveView = &haveView;
            seal->macro = [this] (int i) { static const int mp[6] = { pWeight, pSparkle, pGrit, pSize, pDecay, pMagic }; return proc.getParam (mp[i]) / 100.0f; };
            // a Loop sound latches: one click starts it, the next stops it
            seal->onDown = [this] { const bool loop = proc.getParam (pLoop) > 0.5f; setParam (pTrigger, loop && proc.getParam (pTrigger) > 0.5f ? 0.0f : 1.0f); };
            seal->onUp = [this] { if (proc.getParam (pLoop) < 0.5f) setParam (pTrigger, 0.0f); };
            events = make<EventCards> (pgSummon);
            events->current = [this] { const int i = proc.getPresetIndex() - 1; return (i >= 0 && i < kPresetsPerEvent * evCount) ? i / kPresetsPerEvent : -1; };
            events->pick = [this] (int e) { proc.applyPreset (eventPreset (e)); playNote(); };
            eraGrid = new ui::ChoiceGrid (proc, pEra, 3);
            modeGrid = new ui::ChoiceGrid (proc, pMode, 2);
            for (auto* gr : { eraGrid, modeGrid }) { owned.add (gr); views[pgSummon].addAndMakeVisible (gr); }
            const char* mac[6] = { "Weight", "Sparkle", "Grit", "Size", "Decay", "Magic" };
            const int mp[6] = { pWeight, pSparkle, pGrit, pSize, pDecay, pMagic };
            for (int i = 0; i < 6; ++i) macroKnobs[i] = pk (pgSummon, mp[i], mac[i]);
            const char* mas[6] = { "Tone", "Punch", "Space", "Width", "Occlude", "Gain" };
            const int ma[6] = { pTilt, pPunch, pSpace, pWidth, pOcclude, pGain };
            for (int i = 0; i < 6; ++i) masterBars[i] = pb (pgSummon, ma[i], mas[i]);
            readout = make<TextBlock> (pgSummon);
            readout->plain = true;

            nameBox = make<juce::TextEditor> (pgSummon);
            nameBox->setText ("Fireball of Doom", false);
            nameBox->setFont (grimoire::body (15.0f));
            nameBox->setTooltip ("A name becomes a sound: the same name always gives the same sound. Press Cast.");
            auto* cast = make<Btn> (pgSummon, juce::String ("Cast"));
            cast->help = "Make a sound from the name above and play it.";
            cast->onClick = [this]
            {
                std::vector<float> v ((size_t) kNumParams); uint32_t seed = 0;
                rune::fromName (nameBox->getText().toStdString(), v.data(), seed);
                applyVector (v, [] (int i) { return rune::isSoundParam (i); });
                proc.setSeed (seed);
                runeBox->setText (juce::String (rune::encode (v.data(), seed)), false);
                playNote();
            };
            runeBox = make<juce::TextEditor> (pgSummon);
            runeBox->setMultiLine (true, true);
            runeBox->setReturnKeyStartsNewLine (false);
            runeBox->setFont (grimoire::body (13.0f));
            runeBox->setTooltip ("The sound as a short code you can paste anywhere. Make writes the code for this sound; Load reads one.");
            auto* make1 = make<Btn> (pgSummon, juce::String ("Make"));
            make1->onClick = [this]
            {
                const auto v = allParams();
                runeBox->setText (juce::String (rune::encode (v.data(), proc.currentSeed())), false);       // the seed that decides the takes
            };
            auto* copy = make<Btn> (pgSummon, juce::String ("Copy"));
            copy->onClick = [this] { juce::SystemClipboard::copyTextToClipboard (runeBox->getText()); hover ("Code copied."); };
            auto* load = make<Btn> (pgSummon, juce::String ("Load"));
            load->onClick = [this]
            {
                std::vector<float> v ((size_t) kNumParams); uint32_t seed = 0;
                if (! rune::decode (runeBox->getText().toStdString(), v.data(), seed)) { hover ("That is not a Conjure rune code (or it is damaged)."); return; }
                applyVector (v, [] (int i) { return rune::isSoundParam (i); });
                proc.setSeed (seed);                 // the same takes as where the code was made
                playNote();
            };
            summonButtons = { cast, make1, copy, load };
            humBtn = make<Btn> (pgSummon, juce::String ("Record hum"));
            humBtn->help = "Hum, sing or tap into the plugin's audio input; the sound it hears becomes the sound.";
            humBtn->onClick = [this] { toggleHum(); };
        }

        // Hum-to-sound: records the plugin's audio input; stopping analyses it and loads the sound it found
        void toggleHum()
        {
            if (proc.isRecording()) { if (recFor == 1) finishHum(); return; }
            if (! proc.startRecording())
            {
                hover ("No audio input: enable this plugin's input (sidechain) in your host, route your mic or track to it, and record again.");
                return;
            }
            recFor = 1;
            humBtn->text = "Stop";
            humBtn->on = true;
            humBtn->repaint();
        }

        void finishHum()
        {
            double sr = 48000.0;
            const auto audio = proc.stopRecording (sr);
            recFor = 0;
            humBtn->text = "Record hum";
            humBtn->on = false;
            humBtn->repaint();
            hum::Result res;
            if (audio.size() < 100 || ! hum::analyse (audio.data(), (int) audio.size(), sr, res))
            {
                hover ("Could not find a sound in that recording. Try again, louder and closer.");
                return;
            }
            std::vector<float> v ((size_t) kNumParams);
            hum::toParams (res, v.data());
            applyVector (v, [] (int i) { return evolve::isGenome (i); });
            hover (juce::String (res.pitched ? "Found a pitched sound" : "Found an unpitched sound") + (res.sharp ? " with a sharp start" : "") + ". Played back at the root key.");
            playNote (400);
        }

        void keyMenu (int key)
        {
            juce::PopupMenu m, sub;
            m.addSectionHeader ("Kit key " + juce::String (key + 1));
            m.addItem (1, "Use the current sound");
            for (int i = 0; i < proc.numFactoryPresets(); ++i) sub.addItem (100 + i, proc.presetName (i));
            m.addSubMenu ("Use a preset", sub);
            m.showMenuAsync (juce::PopupMenu::Options(), [this, key] (int r)
            {
                if (r == 1) proc.postEvent (13, (float) key);
                else if (r >= 100) proc.postEvent (1, (float) key, (float) (r - 100));
            });
        }

        //-------------------------------------------------------------------- Layers
        void buildLayers()
        {
            for (int l = 0; l < kLayers; ++l)
            {
                auto* b = make<Btn> (1, juce::String (kRoles[l]));
                b->onClick = [this, l] { selectLayer (l); };
                layerTabs.push_back (b);
                auto* pb2 = make<Btn> (1, juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xb6")));
                pb2->onClick = [this, l] { playLayer (l); };
                layerPlay.push_back (pb2);
            }
            struct K { int k; const char* name; };
            const K knobs[] = { { lLevel, "Level" }, { lPan, "Pan" }, { lDelay, "Delay" }, { lLength, "Length" }, { lAttack, "Attack" }, { lCurve, "Curve" },
                                { lP1, "Control 1" }, { lP2, "Control 2" }, { lPitch, "Pitch" }, { lPenvSemis, "Pitch Env" }, { lPenvMs, "Env Time" },
                                { lCutoff, "Cutoff" }, { lRes, "Resonance" }, { lFenv, "Filter Env" }, { lDepth, "Depth" } };
            layerGen = pc (1, pl (0, lGen), "Generator", true);
            layerFType = pc (1, pl (0, lFType), "Filter");
            layerKey = pt (1, pl (0, lKeyFollow), "Key follow");
            for (const auto& k : knobs) layerKnobs.push_back ({ pb (1, pl (0, k.k), k.name), k.k });
            for (int s = 0; s < kFx; ++s)
            {
                fxPick[s] = pc (1, pfx (0, s, 0), "FX " + juce::String (s + 1));
                fxBars[s][0] = pb (1, pfx (0, s, 1), "A");
                fxBars[s][1] = pb (1, pfx (0, s, 2), "B");
                fxBars[s][2] = pb (1, pfx (0, s, 3), "Mix");
                for (int k = 0; k < 3; ++k) binds[binds.size() - 3 + (size_t) k].relabel = false;
            }
            feedRec = make<Btn> (pgLayers, juce::String ("Record"));
            feedRec->onClick = [this] { toggleFeedRecord(); };
            feedLoad = make<Btn> (pgLayers, juce::String ("Load file"));
            feedLoad->onClick = [this] { loadFeedFile(); };
            selectLayer (1);
        }

        //-------------------------------------------------------------------- Feed: your own sample in a layer
        // Records the plugin's audio input (like Hum), or loads an audio file; the layer shown then plays it.
        void toggleFeedRecord()
        {
            if (proc.isRecording()) { if (recFor == 2) finishFeedRecord(); return; }
            if (! proc.startRecording())
            {
                hover ("No audio input: enable this plugin's input (sidechain) in your host, route your mic or track to it, and record again.");
                return;
            }
            recFor = 2;
            feedRec->text = "Stop"; feedRec->on = true; feedRec->repaint();
        }
        void finishFeedRecord()
        {
            double sr = 48000.0;
            auto audio = proc.stopRecording (sr);
            recFor = 0;
            feedRec->text = "Record"; feedRec->on = false; feedRec->repaint();
            useFeed (std::move (audio), sr);
        }
        void loadFeedFile()
        {
            chooser = std::make_unique<juce::FileChooser> ("A sound for the Feed generator (the first 6 seconds are used)", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
            {
                const auto f = fc.getResult();
                if (f == juce::File()) return;
                juce::AudioFormatManager fm; fm.registerBasicFormats();
                std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
                if (rd == nullptr) { hover ("That file could not be read."); return; }
                const int n = (int) juce::jmin ((juce::int64) (rd->sampleRate * kFeedSeconds), rd->lengthInSamples);
                if (n < 64) { hover ("That file is empty."); return; }
                juce::AudioBuffer<float> buf ((int) juce::jmax (1u, rd->numChannels), n);
                rd->read (&buf, 0, n, 0, true, true);
                std::vector<float> mono ((size_t) n, 0.0f);
                for (int c = 0; c < buf.getNumChannels(); ++c)
                    for (int i = 0; i < n; ++i) mono[(size_t) i] += buf.getSample (c, i) / (float) buf.getNumChannels();
                useFeed (std::move (mono), rd->sampleRate);
            });
        }
        // trims the silence before the sound, brings it to a healthy level, hands it to the engine and points this layer at it
        void useFeed (std::vector<float> a, double sr)
        {
            float pk = 0.0f; for (float x : a) pk = juce::jmax (pk, std::abs (x));
            if (a.size() < 64 || pk < 1.0e-4f) { hover ("That sound is silent."); return; }
            size_t start = 0; while (start < a.size() && std::abs (a[start]) < pk * 0.02f) ++start;
            start = start > (size_t) (0.003 * sr) ? start - (size_t) (0.003 * sr) : 0;
            a.erase (a.begin(), a.begin() + (long) start);
            const float g = 0.9f / pk;
            for (auto& x : a) x *= g;
            const float len = (float) a.size();
            proc.loadMemory (std::move (a), { (float) sr, 1.0f, len, 0.9f, 1.0f });
            setParam (pl (layer, lGen), (float) gFeed);
            setParam (pl (layer, lP1), 0.0f); setParam (pl (layer, lP2), 0.0f);
            setParam (pl (layer, lPitch), 0.0f); setParam (pl (layer, lPenvSemis), 0.0f);
            if (proc.getParam (pl (layer, lLength)) < 400.0f) setParam (pl (layer, lLength), juce::jlimit (400.0f, 8000.0f, len / (float) sr * 1000.0f));
            hover ("Your sound is in the " + juce::String (kRoles[layer]) + " layer (generator: Feed). Control 1 is where it starts, Control 2 how far each hit strays; pitch, filter and FX work as usual.");
            playNote (400);
        }

        void selectLayer (int l)
        {
            layer = l;
            for (int i = 0; i < (int) layerTabs.size(); ++i) layerTabs[(size_t) i]->on = (i == l);
            // every layer widget keeps its slot in `binds`: move them to this layer
            for (auto& b : binds)
                if (b.param >= kGlobal)   // a layer parameter
                    b.param = pl (l, (b.param - kGlobal) % kLayerStride);
            refreshAll();
            repaint();
        }


        //-------------------------------------------------------------------- Vary
        void buildVary()
        {
            varyItems = { pb (2, pVPitch, "Pitch"), pb (2, pVTime, "Timing"), pb (2, pVTone, "Tone"), pb (2, pVLevel, "Level"), pb (2, pVSwap, "Swap"),
                          pc (2, pTakeMode, "Take mode"), pb (2, pTakes, "Takes"), pb (2, pTake, "Locked take"),
                          pt (2, pGate, "Gate (hold)"), pt (2, pLoop, "Loop (latch)"), pt (2, pLive, "Live control"), pb (2, pChoke, "Choke group"), pb (2, pTrigVel, "Trigger velocity"),
                          pc (2, pRepeat, "Auto-repeat"), pb (2, pRepRate, "Rate"), pc (2, pRepDiv, "Sync to"), pb (2, pRepJitter, "Jitter"),
                          pt (2, pAudioTrig, "Audio trigger"), pb (2, pTrigThresh, "Threshold") };
        }

        //-------------------------------------------------------------------- Evolve
        void buildEvolve()
        {
            evolveNote = make<TextBlock> (3);
            evolveNote->text = "Evolve breeds eight new sounds from this one (from subtle to wild). Click a tile to hear it and load it; the star pins a tile as a second parent, and the next Evolve crosses it with the current sound. Undo in your host brings the old sound back.";
            evolveBtn = make<Btn> (3, juce::String ("EVOLVE"), true);
            evolveBtn->onClick = [this] { evolveNow(); };
            auto* clear = make<Btn> (3, juce::String ("Clear pin"));
            clear->onClick = [this] { pinned = -1; for (auto* t : tiles) { t->pinned = false; t->repaint(); } };
            evolveButtons = { evolveBtn, clear };
            for (int i = 0; i < 8; ++i)
            {
                auto* t = make<Tile> (3);
                t->index = i;
                t->onClick = [this] (int k) { hearChild (k); };
                t->onPin = [this] (int k) { pinned = (pinned == k ? -1 : k); for (auto* o : tiles) { o->pinned = (o->index == pinned); o->repaint(); } };
                tiles.push_back (t);
            }
        }

        void evolveNow()
        {
            if (evoEngine == nullptr) { evoEngine = std::make_unique<Engine>(); evoEngine->prepare (44100.0); }
            const auto parent = allParams();
            std::vector<float> other;
            if (pinned >= 0 && pinned < (int) kids.size()) other = kids[(size_t) pinned];
            const uint32_t seed = (uint32_t) juce::Random::getSystemRandom().nextInt (0x7fffffff) | 1u;
            std::vector<std::vector<float>> next;
            evolve::generation (parent.data(), other.empty() ? nullptr : other.data(), next, 8, seed);
            Rng r; r.seed (seed ^ 0x5bd1e995u);
            std::vector<std::vector<float>> audio;
            for (int i = 0; i < 8; ++i)
            {
                auto a = evolve::audition (*evoEngine, next[(size_t) i].data(), 7, 44100.0, 2.5);
                for (int tries = 0; tries < 3 && ! evolve::viable (a); ++tries)
                {
                    evolve::mutate (parent.data(), next[(size_t) i].data(), r, 0.25);
                    a = evolve::audition (*evoEngine, next[(size_t) i].data(), 7, 44100.0, 2.5);
                }
                audio.push_back (std::move (a));
            }
            kids = std::move(next);
            pinned = -1;
            for (int i = 0; i < 8; ++i)
            {
                auto& t = *tiles[(size_t) i];
                const auto& a = audio[(size_t) i];
                t.env.fill (0.0f);
                const size_t frames = a.size() / 2;
                for (size_t f = 0; f < frames; ++f)
                {
                    const size_t bin = std::min (t.env.size() - 1, f * t.env.size() / std::max<size_t> (1, frames));
                    t.env[bin] = std::max (t.env[bin], std::abs (a[f * 2]));
                }
                t.filled = true; t.pinned = false; t.current = false;
                t.repaint();
            }
        }

        void hearChild (int k)
        {
            if (k < 0 || k >= (int) kids.size()) return;
            applyVector (kids[(size_t) k], [] (int i) { return evolve::isGenome (i); });
            for (auto* t : tiles) { t->current = (t->index == k); t->repaint(); }
            playNote();
        }

        //-------------------------------------------------------------------- Chain
        void buildChain()
        {
            chainNote = make<TextBlock> (4);
            chainMinus = make<Btn> (4, juce::String ("-"));
            chainPlus = make<Btn> (4, juce::String ("+"));
            chainMinus->onClick = [this] { setChainLength (chainLength() - 1); };
            chainPlus->onClick = [this] { setChainLength (chainLength() + 1); };
            chainWhich = make<Pick> (4, juce::String ("Chain of"));
            chainWhich->text = [this] { return chainKey < 0 ? juce::String ("The current sound (Chromatic mode)") : "Kit key " + juce::String (chainKey + 1) + ": " + kitKeyName (chainKey); };
            chainWhich->build = [this] (juce::PopupMenu& m)
            {
                m.addItem (1, "The current sound (Chromatic mode)", true, chainKey < 0);
                m.addSeparator();
                for (int k = 0; k < kKitKeys; ++k) m.addItem (10 + k, "Kit key " + juce::String (k + 1) + ": " + kitKeyName (k), true, chainKey == k);
            };
            chainWhich->picked = [this] (int id) { chainKey = id == 1 ? -1 : id - 10; repaint(); };
            for (int i = 0; i < kChainMax; ++i)
            {
                auto& row = chainRows[i];
                row.pick = make<Pick> (4, "Follow-up " + juce::String (i + 1));
                row.pick->text = [this, i]
                {
                    if (chainKey >= 0) { const int k = lastView.kc.step[chainKey][i].slot; return "Kit key " + juce::String (k + 1) + ": " + kitKeyName (k); }
                    return lastView.chainSnap[i] ? juce::String ("Current sound (snapshot)") : proc.presetName (juce::jlimit (0, proc.numFactoryPresets() - 1, lastView.chainPreset[i]));
                };
                row.pick->build = [this] (juce::PopupMenu& m)
                {
                    if (chainKey >= 0) { for (int k = 0; k < kKitKeys; ++k) m.addItem (1000 + k, "Kit key " + juce::String (k + 1) + ": " + kitKeyName (k)); return; }
                    m.addItem (1, "Snapshot of the current sound");
                    m.addSeparator();
                    for (int p = 0; p < proc.numFactoryPresets(); ++p) m.addItem (100 + p, proc.presetName (p));
                };
                row.pick->picked = [this, i] (int id)
                {
                    if (id >= 1000) { if (chainKey >= 0) proc.postEvent (14, (float) (chainKey * 8 + i), 4.0f, (float) (id - 1000)); }
                    else if (id == 1) proc.postEvent (7, (float) i);
                    else proc.postEvent (4, (float) i, (float) (id - 100));
                };
                auto knob = [this, i] (const char* name, float lo, float hi, float def, int dec, const char* unit, int field, float skew) -> Bar*
                {
                    auto* k = make<Bar> (4); k->label = name; k->stacked = true;
                    k->setRange (lo, hi, def, 0.0f, skew); k->decimals = dec; k->unit = unit; k->signedShow = lo < 0;
                    k->onChange = [this, i, field] (float v)
                    {
                        if (chainKey >= 0) proc.postEvent (14, (float) (chainKey * 8 + i), (float) field, v);
                        else proc.postEvent (5, (float) i, (float) field, v);
                    };
                    return k;
                };
                row.delay = knob ("Delay", 1.0f, 4000.0f, 120.0f * (float) (i + 1), 0, "ms", 0, 400.0f);
                row.semis = knob ("Pitch", -36.0f, 36.0f, 0.0f, 1, "st", 1, 0.0f);
                row.gain = knob ("Level", -36.0f, 12.0f, 0.0f, 1, "dB", 2, 0.0f);
                row.chance = knob ("Chance", 0.0f, 1.0f, 1.0f, 2, "", 3, 0.0f);
            }
        }

        int chainLength() const { return chainKey >= 0 ? lastView.kc.n[chainKey] : lastView.chainN; }
        void setChainLength (int n)
        {
            n = juce::jlimit (0, (int) kChainMax, n);
            if (chainKey >= 0) proc.postEvent (15, (float) chainKey, (float) n); else proc.postEvent (6, (float) n);
        }
        const ChainStep& chainStepShown (int i) const { return chainKey >= 0 ? lastView.kc.step[chainKey][i] : lastView.chainStep[i]; }
        juce::String kitKeyName (int k) const
        {
            return lastView.kitSnap[k] ? juce::String ("your sound") : proc.presetName (juce::jlimit (0, proc.numFactoryPresets() - 1, lastView.kitPreset[k]));
        }

        //-------------------------------------------------------------------- RTPC
        void buildRtpc()
        {
            for (int k = 0; k < kLanes; ++k)
            {
                auto* kn = pb (5, laneParam (k), laneName (k));
                kn->stacked = true;
                kn->help += "  Right-click the name to rename the lane.";
                kn->onRightClick = [this, k] { renameLane (k); };
                laneKnobs.push_back (kn);
            }
            routeHint = make<TextBlock> (5);
            routeHint->text = "No routes yet. Press + Route to send a lane (automate it from your host) to any parameter.";
            addRoute = make<Btn> (5, juce::String ("+ Route"));
            addRoute->onClick = [this]
            {
                if (lastView.routeN >= kRoutes) return;
                const int n = lastView.routeN;
                proc.postEvent (9, (float) (n + 1));
                proc.postEvent (8, (float) n, 0.0f, 0.0f);
                proc.postEvent (8, (float) n, 1.0f, (float) pl (1, lPitch));
                proc.postEvent (8, (float) n, 2.0f, 0.0f);
                proc.postEvent (8, (float) n, 3.0f, 1.0f);
                proc.postEvent (8, (float) n, 4.0f, 0.0f);
            };
            for (int i = 0; i < kRoutes; ++i)
            {
                auto& row = routeRows[i];
                row.lane = make<Pick> (5, juce::String());
                row.lane->text = [this, i] { return "Lane " + juce::String (lastView.route[i].lane + 1); };
                row.lane->build = [] (juce::PopupMenu& m) { for (int k = 0; k < kLanes; ++k) m.addItem (k + 1, "Lane " + juce::String (k + 1)); };
                row.lane->picked = [this, i] (int id) { proc.postEvent (8, (float) i, 0.0f, (float) (id - 1)); };
                row.target = make<Pick> (5, juce::String());
                row.target->text = [this, i] { const int t = lastView.route[i].target; return t >= 0 ? targetName (t) : juce::String ("(choose a parameter)"); };
                row.target->build = [this] (juce::PopupMenu& m) { buildTargetMenu (m); };
                row.target->picked = [this, i] (int id) { proc.postEvent (8, (float) i, 1.0f, (float) (id - 1)); };
                row.lo = make<Bar> (5); row.hi = make<Bar> (5);
                row.lo->label = "from"; row.hi->label = "to";
                for (auto* b : { row.lo, row.hi }) { b->setRange (0.0f, 1.0f, 0.0f, 0.01f); b->decimals = 2; }
                row.hi->setRange (0.0f, 1.0f, 1.0f, 0.01f);
                row.lo->onChange = [this, i] (float v) { proc.postEvent (8, (float) i, 2.0f, v); };
                row.hi->onChange = [this, i] (float v) { proc.postEvent (8, (float) i, 3.0f, v); };
                row.curve = make<Pick> (5, juce::String());
                row.curve->text = [this, i] { return juce::String (kCurveNames[juce::jlimit (0, (int) cCurveCount - 1, lastView.route[i].curve)]); };
                row.curve->build = [] (juce::PopupMenu& m) { for (int c = 0; c < cCurveCount; ++c) m.addItem (c + 1, kCurveNames[c]); };
                row.curve->picked = [this, i] (int id) { proc.postEvent (8, (float) i, 4.0f, (float) (id - 1)); };
                row.remove = make<Btn> (5, juce::String ("x"));
                row.remove->onClick = [this, i]
                {
                    // shift the later routes up, then shorten the list
                    for (int k = i; k + 1 < lastView.routeN; ++k)
                    {
                        const auto& n = lastView.route[k + 1];
                        proc.postEvent (8, (float) k, 0.0f, (float) n.lane); proc.postEvent (8, (float) k, 1.0f, (float) n.target);
                        proc.postEvent (8, (float) k, 2.0f, n.lo); proc.postEvent (8, (float) k, 3.0f, n.hi); proc.postEvent (8, (float) k, 4.0f, (float) n.curve);
                    }
                    proc.postEvent (9, (float) juce::jmax (0, lastView.routeN - 1));
                };
            }
        }

        juce::String laneName (int k) const
        {
            const auto s = proc.state->state.getProperty ("laneName" + juce::String (k + 1), "").toString();
            return s.isNotEmpty() ? s : "Lane " + juce::String (k + 1);
        }
        juce::String targetName (int p) const
        {
            if (p < 0 || p >= kNumParams) return {};
            return proc.info (p).name;
        }
        void buildTargetMenu (juce::PopupMenu& m) const
        {
            juce::PopupMenu macros, master;
            for (int p : { pWeight, pSparkle, pGrit, pSize, pDecay, pMagic }) macros.addItem (p + 1, proc.info (p).name);
            for (int p : { pTilt, pPunch, pSpace, pRoomSize, pRoomDecay, pDamp, pWidth, pOcclude, pGain, pVPitch, pVTime, pVTone, pVLevel, pVSwap })
                if (isRouteTarget (p)) master.addItem (p + 1, proc.info (p).name);
            m.addSubMenu ("Macros", macros);
            m.addSubMenu ("Master and variation", master);
            for (int l = 0; l < kLayers; ++l)
            {
                juce::PopupMenu sub;
                for (int k = 0; k < kLayerStride; ++k)
                    if (isRouteTarget (pl (l, k))) sub.addItem (pl (l, k) + 1, proc.info (pl (l, k)).name);
                m.addSubMenu (kRoles[l], sub);
            }
        }

        //-------------------------------------------------------------------- Mod
        void buildMod()
        {
            lfoItems = { pb (pgMod, pLfo1Rate, "LFO 1 rate"), pc (pgMod, pLfo1Shape, "LFO 1 shape"), pb (pgMod, pLfo2Rate, "LFO 2 rate"), pc (pgMod, pLfo2Shape, "LFO 2 shape") };
            meters = make<SourceMeters> (pgMod);
            meters->view = &lastView;
            modHint = make<TextBlock> (pgMod);
            modHint->text = "No mods yet. Press + Mod to let a source (velocity, an LFO, the input level) move any parameter.";
            addMod = make<Btn> (pgMod, juce::String ("+ Mod"));
            addMod->onClick = [this]
            {
                if (lastView.mods.n >= kMods) return;
                const int n = lastView.mods.n;
                proc.postEvent (17, (float) (n + 1));
                proc.postEvent (16, (float) n, 0.0f, (float) mVelocity);
                proc.postEvent (16, (float) n, 1.0f, (float) pl (1, lPitch));
                proc.postEvent (16, (float) n, 2.0f, 0.1f);
                proc.postEvent (16, (float) n, 3.0f, 0.0f);
            };
            for (int i = 0; i < kMods; ++i)
            {
                auto& row = modRows[i];
                row.source = make<Pick> (pgMod, juce::String());
                row.source->text = [this, i] { return juce::String (kModSources[juce::jlimit (0, (int) mSourceCount - 1, lastView.mods.m[i].source)]); };
                row.source->build = [] (juce::PopupMenu& m)
                {
                    m.addSectionHeader ("Of each hit");
                    for (int k = 0; k < mSourceCount; ++k) if (! isRunningSource (k)) m.addItem (k + 1, kModSources[k]);
                    m.addSectionHeader ("Keeps moving");
                    for (int k = 0; k < mSourceCount; ++k) if (isRunningSource (k)) m.addItem (k + 1, kModSources[k]);
                };
                row.source->picked = [this, i] (int id) { proc.postEvent (16, (float) i, 0.0f, (float) (id - 1)); };
                row.target = make<Pick> (pgMod, juce::String());
                row.target->text = [this, i] { const int t = lastView.mods.m[i].target; return t >= 0 ? targetName (t) : juce::String ("(choose a parameter)"); };
                row.target->build = [this] (juce::PopupMenu& m) { buildTargetMenu (m); };
                row.target->picked = [this, i] (int id) { proc.postEvent (16, (float) i, 1.0f, (float) (id - 1)); };
                row.amount = make<Bar> (pgMod);
                row.amount->label = "amount"; row.amount->setRange (-100.0f, 100.0f, 0.0f, 1.0f); row.amount->unit = "%"; row.amount->signedShow = true;
                row.amount->onChange = [this, i] (float v) { proc.postEvent (16, (float) i, 2.0f, v * 0.01f); };
                row.curve = make<Pick> (pgMod, juce::String());
                row.curve->text = [this, i] { return juce::String (kCurveNames[juce::jlimit (0, (int) cCurveCount - 1, lastView.mods.m[i].curve)]); };
                row.curve->build = [] (juce::PopupMenu& m) { for (int c = 0; c < cCurveCount; ++c) m.addItem (c + 1, kCurveNames[c]); };
                row.curve->picked = [this, i] (int id) { proc.postEvent (16, (float) i, 3.0f, (float) (id - 1)); };
                row.remove = make<Btn> (pgMod, juce::String ("x"));
                row.remove->onClick = [this, i]
                {
                    for (int k = i; k + 1 < lastView.mods.n; ++k)
                    {
                        const auto& n = lastView.mods.m[k + 1];
                        proc.postEvent (16, (float) k, 0.0f, (float) n.source); proc.postEvent (16, (float) k, 1.0f, (float) n.target);
                        proc.postEvent (16, (float) k, 2.0f, n.amount); proc.postEvent (16, (float) k, 3.0f, (float) n.curve);
                    }
                    proc.postEvent (17, (float) juce::jmax (0, lastView.mods.n - 1));
                };
            }
        }

        //-------------------------------------------------------------------- Switch
        void buildSwitch()
        {
            switchNote = make<TextBlock> (pgSwitch);
            switchNote->text = "A switch has four states; each state replaces up to eight parameters (a generator, an FX, a macro...). Pick the state with the buttons (or automate Switch A / B). Learn: press it, change the sound until this state is right, press it again; the changes become the state's overrides and the sound goes back to how it was. Names fills all four states with a starting point made from the current sound.";
            for (int sw = 0; sw < kSwitches; ++sw)
            {
                auto& col = swCols[sw];
                col.names = make<Pick> (pgSwitch, juce::String ("Names"));
                col.names->text = [this, sw] { return juce::String (kSwitchSets[juce::jlimit (0, (int) swSetCount - 1, lastView.sw.set[sw])]); };
                col.names->build = [this, sw] (juce::PopupMenu& m)
                {
                    m.addSectionHeader ("Fills all four states (replaces what is there)");
                    for (int k = 1; k < swSetCount; ++k) m.addItem (k + 1, kSwitchSets[k], true, lastView.sw.set[sw] == k);
                    m.addSeparator();
                    m.addItem (1, "Clear this switch");
                };
                col.names->picked = [this, sw] (int id) { proc.postEvent (21, (float) sw, (float) (id - 1)); };
                col.names->help = "What this switch stands for. Surface, Size and Element fill the four states with starting points made from the current sound.";
                for (int st = 0; st < kSwStates; ++st)
                {
                    col.state[st] = make<Btn> (pgSwitch, juce::String());
                    col.state[st]->onClick = [this, sw, st] { setParam (pSwitchA + sw, (float) st); };
                }
                col.learn = make<Btn> (pgSwitch, juce::String ("Learn"));
                col.learn->onClick = [this, sw] { learnSwitch (sw); };
                for (int i = 0; i < kSwOver; ++i)
                {
                    auto& row = col.rows[i];
                    row.target = make<Pick> (pgSwitch, juce::String());
                    row.target->text = [this, sw, i] { const int t = shownOverride (sw, i).param; return t >= 0 ? targetName (t) : juce::String ("(nothing)"); };
                    row.target->build = [this] (juce::PopupMenu& m)
                    {
                        m.addItem (1, "(nothing)");
                        juce::PopupMenu macros, master;
                        for (int p : { pWeight, pSparkle, pGrit, pSize, pDecay, pMagic, pEra }) macros.addItem (p + 2, proc.info (p).name);
                        for (int p : { pTilt, pPunch, pSpace, pRoomSize, pRoomDecay, pDamp, pWidth, pOcclude, pGain, pVPitch, pVTime, pVTone, pVLevel, pVSwap, pGate, pLoop, pChoke })
                            master.addItem (p + 2, proc.info (p).name);
                        m.addSubMenu ("Macros and Era", macros);
                        m.addSubMenu ("Master, variation, holding", master);
                        for (int l = 0; l < kLayers; ++l)
                        {
                            juce::PopupMenu sub;
                            for (int k = 0; k < kLayerStride; ++k) sub.addItem (pl (l, k) + 2, proc.info (pl (l, k)).name);
                            m.addSubMenu (kRoles[l], sub);
                        }
                    };
                    row.target->picked = [this, sw, i] (int id)
                    {
                        const int param = id - 2;
                        proc.postEvent (20, (float) overrideIndex (sw, i), (float) param, param >= 0 ? proc.getParam (param) : 0.0f);     // starts at the sound's own value
                    };
                    row.value = make<Bar> (pgSwitch);
                    row.value->labelW = 0;
                    row.value->onChange = [this, sw, i] (float v) { const int t = shownOverride (sw, i).param; if (t >= 0) proc.postEvent (20, (float) overrideIndex (sw, i), (float) t, v); };
                }
            }
        }
        int switchState (int sw) const { return juce::jlimit (0, (int) kSwStates - 1, (int) std::lround (proc.getParam (pSwitchA + sw))); }
        int overrideIndex (int sw, int i) const { return sw * 32 + switchState (sw) * 8 + i; }
        const Override& shownOverride (int sw, int i) const { return lastView.sw.o[sw][switchState (sw)][i]; }

        // Learn: first press remembers the sound; second press turns what changed since into this state's overrides
        // (the first eight changes) and puts the sound back.
        void learnSwitch (int sw)
        {
            auto& col = swCols[sw];
            if (learning != sw)
            {
                learning = sw; learnRef = allParams(); learnState = switchState (sw);
                for (int k = 0; k < kSwitches; ++k) { swCols[k].learn->on = (k == sw); swCols[k].learn->text = k == sw ? "Store changes" : "Learn"; swCols[k].learn->repaint(); }
                hover ("Learning: now change the sound until this state is right, then press Store changes.");
                return;
            }
            const auto now = allParams();
            int n = 0;
            for (int i = 0; i < kSwOver; ++i) proc.postEvent (20, (float) (sw * 32 + learnState * 8 + i), -1.0f, 0.0f);
            for (int p = 0; p < kNumParams && n < kSwOver; ++p)
            {
                if (! isSwitchTarget (p)) continue;
                const auto& inf = proc.info (p);
                if (std::abs (now[(size_t) p] - learnRef[(size_t) p]) <= (inf.hi - inf.lo) * 1.0e-4f) continue;
                proc.postEvent (20, (float) (sw * 32 + learnState * 8 + n), (float) p, now[(size_t) p]);
                ++n;
            }
            applyVector (learnRef, [] (int p) { return isSwitchTarget (p); });
            setParam (pSwitchA + sw, (float) learnState);
            learning = -1;
            col.learn->on = false; col.learn->text = "Learn"; col.learn->repaint();
            hover (n == 0 ? juce::String ("Nothing changed: the state has no overrides now.") : juce::String (n) + " override" + (n == 1 ? "" : "s") + " stored (a state holds eight).");
        }

        //-------------------------------------------------------------------- Rack
        void buildRack()
        {
            rackHint = make<TextBlock> (pgRack);
            rackHint->text = "Pick one of your Summoner FX in a slot. Its controls appear here. The Rack processes the front pair only.";
            for (int s = 0; s < rack::kSlots; ++s)
            {
                auto& col = rackCols[s];
                col.entry = make<Pick> (pgRack, "Slot " + juce::String (s + 1));
                col.entry->text = [this, s] { const int e = lastView.rack.entry[s]; return e >= 0 ? juce::String (rack::entries()[e].name) : juce::String ("Empty"); };
                col.entry->build = [this, s] (juce::PopupMenu& m)
                {
                    m.addItem (1, "Empty", true, lastView.rack.entry[s] < 0);
                    m.addSeparator();
                    for (int e = 0; e < rack::kEntries; ++e)
                    {
                        const bool owned = (lastView.rackOwned & (1u << e)) != 0;
                        m.addItem (100 + e, juce::String (rack::entries()[e].name) + (owned ? "" : "  (not installed)"), owned, lastView.rack.entry[s] == e);
                    }
                };
                col.entry->picked = [this, s] (int id) { proc.postEvent (10, (float) s, id == 1 ? -1.0f : (float) (id - 100)); };
                col.preset = make<Pick> (pgRack, "Preset");
                col.preset->text = [] { return juce::String ("Load a preset..."); };
                col.preset->build = [this, s] (juce::PopupMenu& m)
                {
                    const int e = lastView.rack.entry[s];
                    if (e < 0) return;
                    const auto& list = rack::entries()[e].presets();
                    for (size_t i = 0; i < list.size(); ++i) m.addItem ((int) i + 1, list[i].name);
                };
                col.preset->picked = [this, s] (int id) { proc.postEvent (12, (float) s, (float) (id - 1)); };
                for (int i = 0; i < rack::kMaxParams; ++i)
                {
                    auto* b = make<Bar> (pgRack);
                    b->onChange = [this, s, i] (float v) { proc.postEvent (11, (float) s, (float) i, v); };
                    col.bars[i] = b;
                }
            }
        }

        //-------------------------------------------------------------------- Render
        void buildRender()
        {
            folderBtn = make<Btn> (pgRender, juce::String());
            folderBtn->onClick = [this]
            {
                chooser = std::make_unique<juce::FileChooser> ("Where should the files go?", juce::File (opt.folder.empty() ? juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getFullPathName() : juce::String (opt.folder)));
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& fc)
                {
                    const auto f = fc.getResult();
                    if (f != juce::File()) { opt.folder = f.getFullPathName().toStdString(); proc.state->state.setProperty ("renderFolder", f.getFullPathName(), nullptr); }
                });
            };
            const auto saved = proc.state->state.getProperty ("renderFolder", "").toString();
            opt.folder = saved.isNotEmpty() ? saved.toStdString() : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Conjure").getFullPathName().toStdString();
            nameTemplate = make<juce::TextEditor> (pgRender);
            soundName = make<juce::TextEditor> (pgRender);
            for (auto* t : { nameTemplate, soundName })
            {
                t->setColour (juce::TextEditor::backgroundColourId, skc::bg);
                t->setColour (juce::TextEditor::textColourId, skc::text);
                t->setColour (juce::TextEditor::outlineColourId, skc::line);
                t->setFont (grimoire::body (14.0f));
            }
            nameTemplate->setText ("{name}_{nn}", false);
            soundName->setText ("conjure", false);
            auto knob = [this] (const char* name, float lo, float hi, float def, int dec, const char* unit, std::function<void (float)> f) -> Bar*
            {
                auto* k = make<Bar> (pgRender); k->label = name;
                k->setRange (lo, hi, def, dec == 0 ? 1.0f : 0.1f); k->decimals = dec; k->unit = unit; k->setValue (def);
                k->onChange = std::move (f);
                return k;
            };
            knobCount = knob ("Takes", 1.0f, 64.0f, 8.0f, 0, "", [this] (float v) { opt.count = (int) v; });
            knobSeed = knob ("Start seed", 1.0f, 9999.0f, 1.0f, 0, "", [this] (float v) { opt.seed = (uint32_t) v; });
            knobPeak = knob ("Peak", -12.0f, 0.0f, -1.0f, 1, "dB", [this] (float v) { opt.peakDb = v; });
            knobTrim = knob ("Trim at", -90.0f, -30.0f, -60.0f, 0, "dB", [this] (float v) { opt.trimDb = v; });
            knobFade = knob ("Fade out", 0.0f, 300.0f, 15.0f, 0, "ms", [this] (float v) { opt.fadeMs = v; });
            auto cyc = [this] (const char* label, std::function<juce::String()> txt, std::function<void (juce::PopupMenu&)> menu, std::function<void (int)> pick) -> Pick*
            {
                auto* p = make<Pick> (pgRender, juce::String (label));
                p->text = std::move (txt); p->build = std::move (menu); p->picked = std::move (pick);
                if (renderPicks.size() < 4) renderPicks.push_back (p);
                return p;
            };
            cyc ("Sample rate", [this] { return juce::String ((int) opt.sr) + " Hz"; },
                 [this] (juce::PopupMenu& m) { m.addItem (1, "44100 Hz", true, opt.sr == 44100.0); m.addItem (2, "48000 Hz", true, opt.sr == 48000.0); m.addItem (3, "96000 Hz", true, opt.sr == 96000.0); },
                 [this] (int id) { opt.sr = id == 1 ? 44100.0 : id == 2 ? 48000.0 : 96000.0; });
            cyc ("Bit depth", [this] { return opt.bits == 32 ? juce::String ("32-bit float") : juce::String (opt.bits) + "-bit"; },
                 [this] (juce::PopupMenu& m) { m.addItem (1, "16-bit", true, opt.bits == 16); m.addItem (2, "24-bit", true, opt.bits == 24); m.addItem (3, "32-bit float", true, opt.bits == 32); },
                 [this] (int id) { opt.bits = id == 1 ? 16 : id == 2 ? 24 : 32; });
            cyc ("Channels", [this]
                 {
                     if (opt.layout == 0) return opt.stereo ? juce::String ("Stereo") : juce::String ("Mono");
                     return juce::String (opt.layout == 1 ? "5.1" : "7.1") + (opt.splitSpeakers ? ", a file per speaker" : ", one file");
                 },
                 [this] (juce::PopupMenu& m)
                 {
                     m.addItem (1, "Stereo", true, opt.layout == 0 && opt.stereo); m.addItem (2, "Mono", true, opt.layout == 0 && ! opt.stereo);
                     m.addSeparator();
                     m.addItem (3, "5.1, one file", true, opt.layout == 1 && ! opt.splitSpeakers); m.addItem (4, "5.1, a file per speaker", true, opt.layout == 1 && opt.splitSpeakers);
                     m.addItem (5, "7.1, one file", true, opt.layout == 2 && ! opt.splitSpeakers); m.addItem (6, "7.1, a file per speaker", true, opt.layout == 2 && opt.splitSpeakers);
                 },
                 [this] (int id) { opt.layout = id <= 2 ? 0 : (id <= 4 ? 1 : 2); if (id <= 2) opt.stereo = id == 1; opt.splitSpeakers = id == 4 || id == 6; });
            cyc ("Level", [this] { return opt.normalise ? juce::String ("Normalise to peak") : juce::String ("As played"); },
                 [this] (juce::PopupMenu& m) { m.addItem (1, "Normalise to peak", true, opt.normalise); m.addItem (2, "As played", true, ! opt.normalise); },
                 [this] (int id) { opt.normalise = id == 1; });
            renderBtn = make<Btn> (pgRender, juce::String ("RENDER"), true);
            renderBtn->onClick = [this] { startRender (0, 0); };
            cancelBtn = make<Btn> (pgRender, juce::String ("Cancel"));
            cancelBtn->onClick = [this] { cancelRender = true; };
            ladderLane = cyc ("Lane", [this] { return "Lane " + juce::String (ladderIndex + 1); },
                              [this] (juce::PopupMenu& m) { for (int k = 0; k < kLanes; ++k) m.addItem (k + 1, "Lane " + juce::String (k + 1), true, k == ladderIndex); },
                              [this] (int id) { ladderIndex = id - 1; });
            ladderBtn = make<Btn> (pgRender, juce::String ("RENDER LADDER"), true);
            ladderBtn->onClick = [this] { startRender (1, ladderIndex); };
            knobLoopLen = knob ("Loop length", 0.5f, 30.0f, 4.0f, 1, "s", [this] (float v) { opt.loopSeconds = v; });
            knobLoopFade = knob ("Crossfade", 10.0f, 2000.0f, 250.0f, 0, "ms", [this] (float v) { opt.loopFadeMs = v; });
            loopBtn = make<Btn> (pgRender, juce::String ("RENDER LOOP"), true);
            loopBtn->onClick = [this] { startRender (2, 0); };
            switchBtn = make<Btn> (pgRender, juce::String ("SWITCHES"), true);
            switchBtn->onClick = [this] { startRender (3, 0); };
            captionName = make<TextBlock> (pgRender); captionName->plain = true; captionName->text = "File name ({name}, {nn} = take number)";
            captionSound = make<TextBlock> (pgRender); captionSound->plain = true; captionSound->text = "Sound name";
            renderProgress = make<ProgressBar> (pgRender); renderProgress->value = &progress;
            renderStatus = make<TextBlock> (pgRender); renderStatus->plain = true;
        }

        std::string currentExtra() const
        {
            juce::MemoryBlock mb;
            proc.getStateInformation (mb);
            if (auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()))
                return xml->getStringAttribute ("extra").toStdString();
            return {};
        }

        // kind: 0 batch, 1 ladder (of `lane`), 2 seamless loops, 3 every switch state
        void startRender (int kind, int lane)
        {
            if (running.load()) return;
            if (worker.joinable()) worker.join();
            render::Job job;
            job.params = allParams();
            job.extra = currentExtra();
            job.opt = opt;
            job.opt.count = (int) knobCount->getValue();
            job.opt.seed = (uint32_t) knobSeed->getValue();
            job.opt.name = nameTemplate->getText().toStdString();
            job.opt.soundName = soundName->getText().toStdString();
            job.opt.loopSeconds = knobLoopLen->getValue(); job.opt.loopFadeMs = knobLoopFade->getValue();
            job.opt.lfe = proc.getParam (kNumParams + 1) / 100.0;        // the kit's LFE amount
            {
                std::vector<float> fa, fm;                               // the Feed sample, if there is one
                if (proc.readMemory (fa, fm) && fm.size() >= 5 && fm[2] >= 64.0f && fa.size() >= (size_t) fm[2])
                { fa.resize ((size_t) fm[2]); job.feed = std::move (fa); job.feedSr = fm[0]; }
            }
            proc.state->state.setProperty ("renderFolder", juce::String (job.opt.folder), nullptr);
            running = true; cancelRender = false; progress = 0.0f;
            resultText = "Rendering...";
            worker = std::thread ([this, job, kind, lane]
            {
                const auto items = kind == 1 ? render::renderLadder (job, lane, &progress, &cancelRender)
                                 : kind == 2 ? render::renderLoops (job, &progress, &cancelRender)
                                 : kind == 3 ? render::renderSwitches (job, &progress, &cancelRender)
                                             : render::renderBatch (job, &progress, &cancelRender);
                static const char* const what[4] = { " (manifest.csv)", " (ladder json)", " (seamless, with loop markers)", " (switches json)" };
                juce::String t;
                if (items.empty()) t = cancelRender.load() ? "Cancelled." : (kind == 3 ? "Nothing was rendered: no switch has overrides (CONTROL > SWITCHES)."
                                                                                       : "Nothing was rendered (is the sound silent, or the folder not writable?).");
                else t = juce::String ((int) items.size()) + " sound" + (items.size() == 1 ? "" : "s") + " written to " + juce::String (job.opt.folder) + what[kind];
                {
                    const juce::SpinLock::ScopedLockType lock (resultLock);
                    pendingResult = t;
                }
                running = false;
            });
        }

        void renameLane (int k)
        {
            auto* aw = new juce::AlertWindow ("Rename lane", "Name this lane (Speed, Health, Distance...):", juce::MessageBoxIconType::NoIcon);
            aw->addTextEditor ("name", laneName (k));
            aw->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
            aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, aw, k] (int r)
            {
                if (r == 1) proc.state->state.setProperty ("laneName" + juce::String (k + 1), aw->getTextEditorContents ("name"), nullptr);
            }), true);
        }

        //======================================================================
        void showPage (int p)
        {
            page = p;
            for (int i = 0; i < kViews; ++i) views[(size_t) i].setVisible (i == p);
            layoutViews();
            refreshAll();
            if (haveView) timerCallback();
            repaint();
        }

        void layoutViews()
        {
            for (int i = 0; i < 3; ++i) subBtns[i]->setBounds (i * 118, 0, 112, 24);
            for (auto& v : views) v.setBounds (0, subH, 860, 432 - subH);
        }

        void card (int v, const juce::String& name, int x, int y, int w, int h) { views[(size_t) v].addCard (name, x, y, w, h); }
        static void at (juce::Component* c, int x, int y, int w, int h) { c->setBounds (x, y, w, h); }

        // every widget has its place once; nothing moves between views
        void layoutAll()
        {
            //---------------- SUMMON (860 x 432): event / era / mode | seal, macros, master | spell, rune code, last hit
            card (pgSummon, "EVENT", 0, 0, 170, 266);
            card (pgSummon, "ERA", 0, 272, 170, 82);
            card (pgSummon, "MODE", 0, 360, 170, 57);
            card (pgSummon, "MACROS", 178, 180, 504, 134);
            card (pgSummon, "MASTER", 178, 320, 504, 108);
            card (pgSummon, "SPELL", 690, 0, 170, 122);
            card (pgSummon, "RUNE CODE", 690, 128, 170, 126);
            card (pgSummon, "LAST HIT", 690, 260, 170, 86);
            at (events, 8, 30, 154, 230);
            at (eraGrid, 8, 300, 154, 50);
            at (modeGrid, 8, 388, 154, 25);
            at (seal, 178, 0, 504, 176);
            for (int i = 0; i < 6; ++i) at (macroKnobs[i], 186 + i * 81, 210, 81, 104);
            for (int i = 0; i < 6; ++i)
            {
                masterBars[i]->labelW = 66; masterBars[i]->valueW = 56;
                at (masterBars[i], 188 + (i / 3) * 244, 350 + (i % 3) * 26, 236, 22);
            }
            at (nameBox, 698, 30, 154, 26);
            at (summonButtons[0], 698, 60, 154, 26);
            at (humBtn, 698, 90, 154, 26);
            at (runeBox, 698, 156, 154, 66);
            at (summonButtons[2], 698, 226, 48, 24);      // Copy
            at (summonButtons[3], 751, 226, 48, 24);      // Load
            at (summonButtons[1], 804, 226, 48, 24);      // Make
            at (readout, 698, 288, 154, 54);
            nameBox->setIndents (8, 4);
            runeBox->setIndents (6, 4);

            //---------------- LAYERS (860 x 400)
            card (pgLayers, "LAYER", 0, 0, 860, 222);
            card (pgLayers, "EFFECTS", 0, 228, 860, 142);
            for (int i = 0; i < (int) layerTabs.size(); ++i)
            {
                at (layerTabs[(size_t) i], 10 + i * 140, 30, 100, 26);
                at (layerPlay[(size_t) i], 10 + i * 140 + 104, 30, 30, 26);
            }
            at (feedRec, 680, 30, 80, 26);
            at (feedLoad, 766, 30, 84, 26);
            const int colX[3] = { 10, 295, 580 };
            auto cellAt = [&] (juce::Component* c, int col, int row) { at (c, colX[col], 62 + row * 26, 270, 22); };
            for (int i = 0; i < 6; ++i) cellAt (layerKnobs[(size_t) i].knob, 0, i);
            cellAt (layerGen, 1, 0);
            for (int i = 0; i < 5; ++i) cellAt (layerKnobs[(size_t) (6 + i)].knob, 1, i + 1);
            cellAt (layerFType, 2, 0);
            for (int i = 0; i < 4; ++i) cellAt (layerKnobs[(size_t) (11 + i)].knob, 2, i + 1);
            cellAt (layerKey, 2, 5);
            for (int s = 0; s < kFx; ++s)
            {
                const int y = 258 + s * 28;
                at (fxPick[s], 10, y, 250, 22);
                for (int k = 0; k < 3; ++k) fxBars[s][k]->labelW = k == 2 ? 36 : 26;
                at (fxBars[s][0], 270, y, 186, 22);
                at (fxBars[s][1], 466, y, 186, 22);
                at (fxBars[s][2], 662, y, 188, 22);
            }

            //---------------- VARY
            card (pgVary, "VARIATION", 0, 0, 420, 162);
            card (pgVary, "TAKES", 0, 168, 420, 110);
            card (pgVary, "HOLDING", 430, 0, 430, 162);
            card (pgVary, "AUTO-REPEAT", 430, 168, 430, 136);
            card (pgVary, "AUDIO TRIGGER", 430, 310, 430, 84);
            for (int i = 0; i < 5; ++i) at (varyItems[i], 10, 30 + i * 26, 400, 22);
            for (int i = 0; i < 3; ++i) at (varyItems[5 + i], 10, 198 + i * 26, 400, 22);
            for (int i = 0; i < 5; ++i) at (varyItems[8 + i], 440, 30 + i * 26, 410, 22);
            for (int i = 0; i < 4; ++i) at (varyItems[13 + i], 440, 198 + i * 26, 410, 22);
            for (int i = 0; i < 2; ++i) at (varyItems[17 + i], 440, 340 + i * 26, 410, 22);

            //---------------- EVOLVE
            card (pgEvolve, "EVOLVE", 0, 0, 860, 396);
            at (evolveButtons[0], 10, 30, 150, 26);
            at (evolveButtons[1], 170, 30, 110, 26);
            at (evolveNote, 10, 62, 840, 34);
            for (int i = 0; i < 8; ++i) at (tiles[(size_t) i], 10 + (i % 4) * 210, 100 + (i / 4) * 146, 205, 140);

            //---------------- CHAIN
            card (pgChain, "CHAIN", 0, 0, 860, 392);
            at (chainMinus, 10, 30, 34, 26);
            at (chainPlus, 50, 30, 34, 26);
            at (chainWhich, 96, 30, 420, 26);
            at (chainNote, 10, 62, 840, 34);
            for (int i = 0; i < kChainMax; ++i)
            {
                const int y = 102 + i * 46;
                auto& r = chainRows[i];
                at (r.pick, 10, y + 14, 270, 22);
                at (r.delay, 290, y, 135, 36); at (r.semis, 435, y, 135, 36); at (r.gain, 580, y, 135, 36); at (r.chance, 725, y, 125, 36);
            }

            //---------------- RACK (three slots; the controls scroll)
            rackHint->centred = true;
            at (rackHint, 10, 140, 840, 100);
            for (int s = 0; s < rack::kSlots; ++s)
            {
                card (pgRack, "SLOT " + juce::String (s + 1), s * 290, 0, 280, 396);
                auto& c = rackCols[s];
                at (c.entry, s * 290 + 10, 30, 260, 22);
                at (c.preset, s * 290 + 10, 56, 260, 22);
                views[pgRack].addAndMakeVisible (rackVp[s]);
                rackVp[s].setViewedComponent (&rackBox[s], false);
                rackVp[s].setScrollBarsShown (true, false);
                rackVp[s].setScrollBarThickness (8);
                at (&rackVp[s], s * 290 + 6, 84, 268, 306);
                rackBox[s].setSize (250, rack::kMaxParams * 24);
                for (int i = 0; i < rack::kMaxParams; ++i)
                {
                    rackBox[s].addAndMakeVisible (c.bars[i]);
                    c.bars[i]->labelW = 100; c.bars[i]->valueW = 56;
                    at (c.bars[i], 0, i * 24, 246, 22);
                }
            }

            //---------------- LANES and routes
            card (pgRtpc, "LANES", 0, 0, 860, 68);
            card (pgRtpc, "ROUTES: WHERE EACH LANE GOES", 0, 74, 860, 326);
            for (int k = 0; k < kLanes; ++k) at (laneKnobs[(size_t) k], 10 + k * 105, 28, 98, 36);
            at (addRoute, 750, 78, 100, 20);
            routeHint->centred = true;
            at (routeHint, 10, 150, 840, 100);
            views[pgRtpc].addAndMakeVisible (routeVp);
            routeVp.setViewedComponent (&routeBox, false);
            routeVp.setScrollBarsShown (true, false);
            routeVp.setScrollBarThickness (8);
            at (&routeVp, 6, 104, 848, 292);
            routeBox.setSize (830, kRoutes * 24);
            for (int i = 0; i < kRoutes; ++i)
            {
                auto& r = routeRows[i];
                for (auto* c : { (juce::Component*) r.lane, (juce::Component*) r.target, (juce::Component*) r.lo, (juce::Component*) r.hi, (juce::Component*) r.curve, (juce::Component*) r.remove })
                    routeBox.addAndMakeVisible (c);
                const int y = i * 24;
                r.lo->labelW = 40; r.hi->labelW = 28; r.lo->valueW = r.hi->valueW = 42;
                at (r.lane, 4, y, 70, 22); at (r.target, 80, y, 230, 22); at (r.lo, 316, y, 160, 22); at (r.hi, 482, y, 150, 22);
                at (r.curve, 640, y, 130, 22); at (r.remove, 776, y, 40, 22);
            }

            //---------------- MODS
            card (pgMod, "LFOS", 0, 0, 420, 130);
            card (pgMod, "SOURCES RIGHT NOW", 430, 0, 430, 130);
            card (pgMod, "MODS: A SOURCE MOVES A PARAMETER", 0, 136, 860, 264);
            for (int i = 0; i < 4; ++i) at (lfoItems[(size_t) i], 10, 30 + i * 24, 400, 22);
            at (meters, 440, 32, 410, 96);
            at (addMod, 750, 140, 100, 20);
            modHint->centred = true;
            at (modHint, 10, 200, 840, 100);
            for (int i = 0; i < kMods; ++i)
            {
                const int y = 168 + i * 28;
                auto& r = modRows[i];
                r.amount->labelW = 62;
                at (r.source, 10, y, 130, 22); at (r.target, 146, y, 300, 22); at (r.amount, 452, y, 262, 22); at (r.curve, 720, y, 90, 22); at (r.remove, 816, y, 34, 22);
            }

            //---------------- SWITCHES
            for (int sw = 0; sw < kSwitches; ++sw)
            {
                auto& c = swCols[sw];
                const int x = sw * 430;
                card (pgSwitch, sw == 0 ? "SWITCH A" : "SWITCH B", x, 0, 430, 316);
                at (c.names, x + 10, 30, 210, 22);
                at (c.learn, x + 330, 29, 90, 24);
                for (int st = 0; st < kSwStates; ++st) at (c.state[st], x + 10 + st * 104, 58, 100, 24);
                for (int i = 0; i < kSwOver; ++i)
                {
                    at (c.rows[i].target, x + 10, 90 + i * 28, 190, 22);
                    at (c.rows[i].value, x + 206, 90 + i * 28, 214, 22);
                }
            }
            at (switchNote, 4, 322, 852, 74);

            //---------------- RENDER
            card (pgRender, "BATCH RENDER", 0, 0, 860, 232);
            card (pgRender, "LADDER: ONE LANE AT 0 / 25 / 50 / 75 / 100 %", 0, 238, 420, 122);
            card (pgRender, "SEAMLESS LOOP, AND EVERY SWITCH STATE", 430, 238, 430, 122);
            at (folderBtn, 10, 30, 840, 24);
            at (captionName, 10, 58, 410, 16); at (captionSound, 440, 58, 410, 16);
            at (nameTemplate, 10, 76, 410, 26); at (soundName, 440, 76, 410, 26);
            Bar* rb[5] = { knobCount, knobSeed, knobPeak, knobTrim, knobFade };
            for (int i = 0; i < 3; ++i) at (rb[i], 10, 110 + i * 26, 270, 22);
            for (int i = 0; i < 2; ++i) at (rb[3 + i], 295, 110 + i * 26, 270, 22);
            at (renderPicks[0], 580, 110, 270, 22); at (renderPicks[1], 580, 136, 270, 22); at (renderPicks[2], 580, 162, 270, 22); at (renderPicks[3], 295, 162, 270, 22);
            for (auto* p : renderPicks) p->labelW = 90;
            at (renderBtn, 10, 194, 200, 30);
            at (cancelBtn, 220, 194, 100, 30);
            at (renderProgress, 332, 204, 518, 10);
            at (ladderLane, 10, 270, 400, 22);
            at (ladderBtn, 10, 300, 200, 30);
            at (knobLoopLen, 440, 270, 410, 22);
            at (knobLoopFade, 440, 296, 410, 22);
            at (loopBtn, 440, 324, 200, 28);
            at (switchBtn, 650, 324, 200, 28);
            ladderLane->labelW = 60;
            at (renderStatus, 4, 366, 852, 56);
        }

        // what a view shows only when the engine says so starts hidden
        void hideDynamic()
        {
            for (auto& r : routeRows)
                for (auto* c : { (juce::Component*) r.lane, (juce::Component*) r.target, (juce::Component*) r.lo, (juce::Component*) r.hi, (juce::Component*) r.curve, (juce::Component*) r.remove })
                    c->setVisible (false);
            for (auto& r : modRows)
                for (auto* c : { (juce::Component*) r.source, (juce::Component*) r.target, (juce::Component*) r.amount, (juce::Component*) r.curve, (juce::Component*) r.remove })
                    c->setVisible (false);
            for (auto& c : rackCols)
            {
                c.preset->setVisible (false);
                for (auto* b : c.bars) b->setVisible (false);
            }
            for (auto& c : swCols) for (auto& r : c.rows) r.value->setVisible (false);
            cancelBtn->setVisible (false);
        }

        //======================================================================
        void refreshAll()
        {
            for (auto& b : binds)
            {
                const float v = proc.getParam (b.param);
                if (b.knob != nullptr && ! b.knob->isDragging()) { b.knob->setValue (v); if (b.param >= kGlobal) b.knob->label = layerLabel (b.param); b.knob->help = proc.paramHelp (b.param); }
                if (b.bar != nullptr && ! b.bar->isDragging())
                {
                    b.bar->setValue (v);
                    if (b.param >= kGlobal && b.relabel) b.bar->label = layerLabel (b.param);
                }
                if (b.pick != nullptr) b.pick->repaint();
            }
        }

        // a short label for a layer parameter: the name without the role prefix
        juce::String layerLabel (int param) const
        {
            auto n = juce::String (proc.info (param).name);
            const auto role = juce::String (kRoles[layer]) + " ";
            if (n.startsWith (role)) n = n.fromFirstOccurrenceOf (role, false, false);
            if (n.startsWith ("FX")) n = n.fromFirstOccurrenceOf (" ", false, false);
            return n;
        }

        void timerCallback() override
        {
            haveView = proc.copyView (lastView) || haveView;
            if (! proc.isRecording())      // the buffer filled up
            {
                if (recFor == 1) finishHum();
                else if (recFor == 2) finishFeedRecord();
            }
            if (proc.isRecording())
                hover ("Recording... " + juce::String (proc.recordedSeconds(), 1) + (recFor == 2 ? " s. Make your sound, then press Stop (the first 6 seconds are kept)." : " s. Hum, sing or tap, then press Stop."));
            if (seal != nullptr) seal->loopOn = haveView && lastView.loopOn;
            if (juce::SpinLock::ScopedTryLockType l (resultLock); l.isLocked() && pendingResult.isNotEmpty())
            {
                resultText = pendingResult; pendingResult = {};
                hover (resultText);
            }
            if (msg.isNotEmpty() && ++msgAge > 100 && ! proc.isRecording()) { msg = {}; repaint(); }
            refreshAll();
            strip.tick (proc.getParam (pLoop) > 0.5f, haveView && lastView.voices > 0, haveView && lastView.loopOn);
            if (haveView)
            {
                strip.keys.kit = proc.getParam (pMode) > 0.5f;
                strip.keys.kitLow = (int) std::lround (proc.getParam (pKitLow));
            }
            if (page == pgSummon)
            {
                events->repaint();
                if (haveView) readout->set ("take " + juce::String (lastView.take) + "\nvoices " + juce::String (lastView.voices) + "\nseed " + juce::String ((int) lastView.seed)
                                            + (lastView.loopOn ? "\nLOOP playing" : juce::String()));
            }
            // pages fed by the engine's state
            if (page == 4 && haveView)
            {
                chainWhich->repaint();
                if (chainNoteFor != chainKey)
                {
                    chainNoteFor = chainKey;
                    chainNote->set (chainKey < 0 ? "A chain plays more sounds after the main one: a chest opens (creak), clicks (latch), then coins sparkle. Each follow-up is any preset or a snapshot of the current sound. This chain plays in Chromatic mode."
                                                 : "Kit mode: this key's own chain. Each follow-up is another kit key, played after a delay (a follow-up does not start its own chain).");
                }
                for (int i = 0; i < kChainMax; ++i)
                {
                    auto& r = chainRows[i];
                    const bool live = i < chainLength();
                    for (auto* c : { (juce::Component*) r.pick, (juce::Component*) r.delay, (juce::Component*) r.semis, (juce::Component*) r.gain, (juce::Component*) r.chance })
                        c->setAlpha (live ? 1.0f : 0.4f);
                    const ChainStep& cs = chainStepShown (i);
                    if (! r.delay->isDragging()) r.delay->setValue (cs.delayMs);
                    if (! r.semis->isDragging()) r.semis->setValue (cs.semis);
                    if (! r.gain->isDragging()) r.gain->setValue (cs.gainDb);
                    if (! r.chance->isDragging()) r.chance->setValue (cs.chance);
                    r.pick->repaint();
                }
            }
            if (page == 5 && haveView)
            {
                for (int k = 0; k < kLanes; ++k) laneKnobs[(size_t) k]->label = laneName (k);
                for (int i = 0; i < kRoutes; ++i)
                {
                    auto& r = routeRows[i];
                    const bool live = i < lastView.routeN;
                    for (auto* c : { (juce::Component*) r.lane, (juce::Component*) r.target, (juce::Component*) r.lo, (juce::Component*) r.hi, (juce::Component*) r.curve, (juce::Component*) r.remove })
                        c->setVisible (live);
                    if (live)
                    {
                        r.lo->setValue (lastView.route[i].lo); r.hi->setValue (lastView.route[i].hi);
                        r.lane->repaint(); r.target->repaint(); r.curve->repaint();
                    }
                }
                addRoute->setVisible (lastView.routeN < kRoutes);
            }
            if (page == pgMod && haveView)
            {
                for (int i = 0; i < kMods; ++i)
                {
                    auto& r = modRows[i];
                    const bool live = i < lastView.mods.n;
                    for (auto* c : { (juce::Component*) r.source, (juce::Component*) r.target, (juce::Component*) r.amount, (juce::Component*) r.curve, (juce::Component*) r.remove })
                        c->setVisible (live);
                    if (live)
                    {
                        r.amount->setValue (lastView.mods.m[i].amount * 100.0f);
                        r.source->repaint(); r.target->repaint(); r.curve->repaint();
                    }
                }
                addMod->setVisible (lastView.mods.n < kMods);
                meters->repaint();
            }
            if (page == pgSwitch && haveView)
            {
                for (int sw = 0; sw < kSwitches; ++sw)
                {
                    auto& c = swCols[sw];
                    const int cur = switchState (sw), set = lastView.sw.set[sw];
                    c.names->repaint();
                    for (int st = 0; st < kSwStates; ++st)
                    {
                        const auto name = juce::String (switchStateName (set, st));
                        if (c.state[st]->text != name || c.state[st]->on != (st == cur)) { c.state[st]->text = name; c.state[st]->on = (st == cur); c.state[st]->repaint(); }
                    }
                    for (int i = 0; i < kSwOver; ++i)
                    {
                        auto& r = c.rows[i];
                        const Override& o = shownOverride (sw, i);
                        r.target->repaint();
                        r.value->setVisible (o.param >= 0);
                        if (o.param < 0) continue;
                        const auto& inf = proc.info (o.param);
                        r.value->label = {}; r.value->unit = inf.unit; r.value->decimals = inf.decimals; r.value->signedShow = inf.signedDisplay;
                        r.value->toggle = inf.kind == 1;
                        r.value->choices.clear();
                        if (inf.kind == 2) for (int k = 0; k < inf.numChoices; ++k) r.value->choices.add (inf.choices[k]);
                        r.value->setRange (inf.lo, inf.hi, inf.def, inf.step >= 1.0f ? 1.0f : 0.01f, inf.skewCentre);
                        r.value->setValue (o.value);
                        r.value->repaint();
                    }
                }
            }
            if (page == 5 && haveView) routeHint->setVisible (lastView.routeN == 0);
            if (page == pgMod && haveView) modHint->setVisible (lastView.mods.n == 0);
            if (page == pgRack && haveView)
            {
                bool anyRack = false;
                for (int s = 0; s < rack::kSlots; ++s) anyRack = anyRack || lastView.rack.entry[s] >= 0;
                rackHint->setVisible (! anyRack);
                for (int s = 0; s < rack::kSlots; ++s)
                {
                    auto& c = rackCols[s];
                    const int e = lastView.rack.entry[s];
                    c.entry->repaint();
                    c.preset->setVisible (e >= 0);
                    for (int i = 0; i < rack::kMaxParams; ++i)
                    {
                        auto* b = c.bars[i];
                        const bool used = e >= 0 && i < rack::entries()[e].numParams;
                        b->setVisible (used);
                        if (! used) continue;
                        const auto& inf = rack::entries()[e].params[i];
                        b->label = inf.name; b->unit = inf.unit; b->decimals = inf.decimals; b->signedShow = inf.signedDisplay;
                        b->toggle = inf.kind == 1;
                        b->choices.clear();
                        if (inf.kind == 2) for (int k = 0; k < inf.numChoices; ++k) b->choices.add (inf.choices[k]);
                        b->setRange (inf.lo, inf.hi, inf.def, inf.step >= 1.0f ? 1.0f : 0.01f, inf.skewCentre);
                        b->setValue (lastView.rack.v[s][i]);
                    }
                }
            }
            if (page == pgRender)
            {
                folderBtn->text = "Folder: " + juce::String (opt.folder);
                for (auto* b : { renderBtn, ladderBtn, loopBtn, switchBtn }) { b->setEnabled (! running.load()); b->setAlpha (running.load() ? 0.4f : 1.0f); }
                cancelBtn->setVisible (running.load());
                renderProgress->repaint();
                renderStatus->set (resultText);
            }
        }

        //======================================================================
        ConjureProcessor& proc;
        int page = 0, layer = 1, tab = 0, subH = 0, msgAge = 0;
        int subSel[5] = {};
        juce::String msg;
        std::array<ui::Page, kViews> views;
        juce::Viewport routeVp, rackVp[rack::kSlots];
        juce::Component routeBox, rackBox[rack::kSlots];
        juce::OwnedArray<juce::Component> owned;
        std::vector<Bind> binds;
        std::vector<Btn*> layerPlay;
        Btn* subBtns[3] = {};

        Dsp::View lastView {};
        bool haveView = false;

        // Summon
        Seal* seal = nullptr;
        EventCards* events = nullptr;
        ui::ChoiceGrid *eraGrid = nullptr, *modeGrid = nullptr;
        Knob* macroKnobs[6] = {};
        Bar* masterBars[6] = {};
        TextBlock *readout = nullptr, *routeHint = nullptr, *modHint = nullptr, *rackHint = nullptr, *evolveNote = nullptr, *chainNote = nullptr,
                  *switchNote = nullptr, *captionName = nullptr, *captionSound = nullptr, *renderStatus = nullptr;
        juce::TextEditor *nameBox = nullptr, *runeBox = nullptr;
        std::vector<Btn*> summonButtons;
        Btn* humBtn = nullptr;
        int recFor = 0;                       // who is recording the input: 0 nobody, 1 Hum, 2 the Feed sample
        // Layers
        Btn *feedRec = nullptr, *feedLoad = nullptr;
        std::vector<Btn*> layerTabs;
        struct LK { Bar* knob; int local; };
        std::vector<LK> layerKnobs;
        Pick *layerGen = nullptr, *layerFType = nullptr;
        Bar* layerKey = nullptr;
        Pick* fxPick[kFx] = {};
        Bar* fxBars[kFx][3] = {};
        // Vary
        std::vector<juce::Component*> varyItems, lfoItems;
        // Evolve
        Btn* evolveBtn = nullptr;
        std::vector<Btn*> evolveButtons;
        std::vector<Tile*> tiles;
        std::vector<std::vector<float>> kids;
        int pinned = -1;
        std::unique_ptr<Engine> evoEngine;
        // Chain
        Btn *chainMinus = nullptr, *chainPlus = nullptr;
        Pick* chainWhich = nullptr;
        int chainKey = -1;                    // -1: the Chromatic chain; 0..15: that kit key's chain
        int chainNoteFor = -2;
        struct ChainRow { Pick* pick; Bar *delay, *semis, *gain, *chance; } chainRows[kChainMax] = {};
        // RTPC
        std::vector<Bar*> laneKnobs;
        Btn* addRoute = nullptr;
        struct RouteRow { Pick *lane, *target, *curve; Bar *lo, *hi; Btn* remove; } routeRows[kRoutes] = {};
        // Mod
        Btn* addMod = nullptr;
        SourceMeters* meters = nullptr;
        struct ModRow { Pick *source, *target, *curve; Bar* amount; Btn* remove; } modRows[kMods] = {};
        // Switch
        struct SwRow { Pick* target; Bar* value; };
        struct SwCol { Pick* names; Btn* state[kSwStates]; Btn* learn; SwRow rows[kSwOver]; } swCols[kSwitches] = {};
        int learning = -1, learnState = 0;
        std::vector<float> learnRef;
        // Rack
        struct RackCol { Pick *entry, *preset; Bar* bars[rack::kMaxParams]; } rackCols[rack::kSlots] = {};
        // Render
        render::Options opt;
        Btn *folderBtn = nullptr, *renderBtn = nullptr, *cancelBtn = nullptr, *ladderBtn = nullptr, *loopBtn = nullptr, *switchBtn = nullptr;
        Bar *knobLoopLen = nullptr, *knobLoopFade = nullptr;
        juce::TextEditor *nameTemplate = nullptr, *soundName = nullptr;
        Bar *knobCount = nullptr, *knobSeed = nullptr, *knobPeak = nullptr, *knobTrim = nullptr, *knobFade = nullptr;
        Pick* ladderLane = nullptr;
        std::vector<Pick*> renderPicks;
        ProgressBar* renderProgress = nullptr;
        int ladderIndex = 0;
        std::unique_ptr<juce::FileChooser> chooser;
        std::thread worker;
        std::atomic<bool> running { false }, cancelRender { false };
        std::atomic<float> progress { 0.0f };
        juce::SpinLock resultLock;
        juce::String pendingResult, resultText;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Host)
    };

    //==========================================================================
    class ConjureEditor : public sk::ui::Editor
    {
    public:
        explicit ConjureEditor (ConjureProcessor& p)
            : Editor (p, { "Con", "jure", "sounds for games, summoned", "CONJURE", "SOUNDS FOR GAMES",
                           { "SUMMON", "SOUND", "CHAIN", "CONTROL", "RENDER" }, sk::ui::Emblem::rune, 2, "BOOK II", 2, true }),
              host (p)
        {
            setHost (host);
            setStrip (host.strip);
            onTab = [this] (int t) { host.setTab (t); };
            finish();
        }

    private:
        Host host;
    };
}

juce::AudioProcessorEditor* ConjureTraits::createEditor (sk::SkProcessorBase& p)
{
    skc::grimoireAccent() = { gc::ember, gc::emberHi, gc::bone, gc::glow };     // (other plugins' editors may have set their own)
    skc::applyStyle();
    return sk::ui::makeEditor<ConjureEditor> (static_cast<ConjureProcessor&> (p));
}
