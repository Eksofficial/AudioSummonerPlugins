// Conjure's editor, on the GRAND HAND (sk::ui::Editor, frame 3 = the wide Hand, Book II, 900 x 624 made by sk::ui::makeEditor):
//   THE PLATE (860 x 212)  the event list with Era and Mode, the seal (SUMMON, and the last hit drawn round it), the keyboard and
//                          the read-out; at the right a board of module chips (STRIKE BODY TAIL TEXTURE | SPELL EVOLVE VARY CHAIN
//                          RACK | LANES MODS SWITCH RENDER) over the transport (PLAY, STOP, LOOP, PANIC); a gear in the corner.
//   THE ROW (3 cards of 1 unit + 1 of 2 units): THE CHARACTER (Weight, Sparkle, Grit, Magic), THE SPACE (Size, Decay, Space,
//                          Occlude), THE OUTPUT (Gain, Tone, Punch, Width), each with a picture that reads all four; and
//                          THE CRAFT, the module picked on the plate (its sub-pages sit in the small tab row at its head).
//   THE GEAR (call-out)    Headphones, LFE send, Lock Randomness, RESEED, Ceiling, the room, Root and Kit Low keys.
// Modules (the big card): the four layers share one view (BASIC | MORE | FX), then Spell, Evolve, Vary, Chain, Rack, Lanes,
// Mods, Switches and Render, each with its own sub-pages. Nothing changes in the engine, the parameters or the engine commands.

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
    // The ten events as a list (two columns of five) with a small glyph each. Click one to load its first preset.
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
                glyph (g, i, r.getX() + 13.0f, r.getCentreY(), sel ? skc::bg : (hov ? skc::text : skc::dim));
                g.setColour (sel ? skc::bg : skc::text);
                g.setFont (grimoire::display (12.5f));
                g.drawFittedText (names[i], r.toNearestInt().withTrimmedLeft (27).withTrimmedRight (2), juce::Justification::centredLeft, 1, 0.8f);
            }
        }
        void mouseMove (const juce::MouseEvent& e) override { const int i = indexAt (e.position); if (i != hover) { hover = i; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override { const int i = indexAt (e.position); if (i >= 0 && pick) pick (i); }

    private:
        int hover = -1;
        juce::Rectangle<float> rowRect (int i) const
        {
            const float cw = ((float) getWidth() - 4.0f) * 0.5f, pitch = (float) getHeight() / 5.0f;
            return { (float) (i / 5) * (cw + 4.0f), (float) (i % 5) * pitch, cw, pitch - 3.0f };
        }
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
        // the value (click it to type): at the right, on the label line when stacked
        bool onValueArea (const juce::MouseEvent& e) const { return continuous() && e.x >= getWidth() - valueW && (! stacked || e.y < 15); }
        void mouseMove (const juce::MouseEvent& e) override { setMouseCursor (onValueArea (e) ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::NormalCursor); }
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
            if (onValueArea (e) && e.mouseWasClicked() && ! e.mods.isRightButtonDown())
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
        bool dim = false, stacked = false;       // stacked: the name above the box
        int labelW = -1;
        juce::String getTooltip() override { return help; }

        void paint (juce::Graphics& g) override
        {
            const int w = getWidth(), h = getHeight();
            const bool st = stacked && label.isNotEmpty();
            const int lw = (label.isEmpty() || st) ? 0 : (labelW >= 0 ? labelW : juce::jmin (100, w * 4 / 10));
            if (lw > 0)
            {
                g.setColour (skc::dim); g.setFont (skc::sans (11.5f));
                g.drawText (label, 0, 0, lw - 6, h, juce::Justification::centredLeft, true);
            }
            if (st) { g.setColour (skc::dim); g.setFont (skc::sans (11.5f)); g.drawText (label, 0, 0, w, 15, juce::Justification::centredLeft, true); }
            const auto b = st ? juce::Rectangle<float> (0.0f, 15.0f, (float) w, (float) h - 16.0f)
                              : juce::Rectangle<float> ((float) lw, 1.0f, (float) (w - lw), (float) h - 2.0f);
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
                const float cw = (float) getWidth() / 3.0f;
                const auto r = juce::Rectangle<float> ((float) (i % 3) * cw, (float) (i / 3) * 28.0f, cw - 8.0f, 26.0f);
                g.setColour (skc::dim); g.setFont (skc::sans (11.0f));
                g.drawText (kModSources[i], r.withHeight (14.0f), juce::Justification::centredLeft, false);
                const auto bar = r.withTrimmedTop (16.0f).withHeight (6.0f);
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
                    g.setFont (grimoire::display (juce::jmin (12.0f, ww * 0.85f)));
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
                        g.setFont (grimoire::display (juce::jmin (11.0f, ww * 0.7f)));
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
            g.setFont (grimoire::display (12.0f));
            g.drawText (juce::String (index + 1), r.reduced (6.0f, 3.0f).withHeight (14.0f), juce::Justification::centredLeft, false);
            if (! filled) return;
            auto a = r.reduced (6.0f, 4.0f).withTrimmedTop (16.0f);
            const float bw = a.getWidth() / (float) env.size();
            for (size_t i = 0; i < env.size(); ++i)
            {
                const float h = juce::jlimit (0.0f, 1.0f, std::sqrt (env[i])) * a.getHeight();
                g.setColour (skc::brass.withAlpha (0.4f + 0.6f * h / juce::jmax (1.0f, a.getHeight())));
                g.fillRect (a.getX() + (float) i * bw, a.getBottom() - h, juce::jmax (1.0f, bw - 1.0f), h);
            }
            grimoire::star (g, r.getRight() - 11.0f, r.getY() + 10.0f, pinned ? 6.0f : 4.5f, pinned ? skc::alert : skc::border);
        }
        void mouseEnter (const juce::MouseEvent&) override { hovering = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hovering = false; repaint(); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! filled || ! getLocalBounds().contains (e.getPosition())) return;
            if (e.mods.isRightButtonDown() || (e.position.x > (float) getWidth() - 24.0f && e.position.y < 20.0f)) { if (onPin) onPin (index); }
            else if (onClick) onClick (index);
        }

    private:
        bool hovering = false;
    };

    //==========================================================================
    // The transport on the plate: PLAY, STOP, LOOP, PANIC (the keyboard is a component of its own, placed by the editor).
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
            const int w = (getWidth() - 3 * 4) / 4;
            int x = 0;
            for (auto* b : { &play, &stop, &loop, &panic }) { b->setBounds (x, 0, w, getHeight()); x += w + 4; }
        }
    private:
        bool lastLoopSounding = false;
    };

    //==========================================================================
    // A choice as a stepper: the name above, and a box with the current choice between two arrows (the left third steps back,
    // anywhere else steps on).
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
            g.setFont (skc::sans (11.0f));
            g.setColour (skc::dim);
            g.drawText (skc::tr (label), 0, 0, getWidth(), 14, juce::Justification::centredLeft, true);
            const auto box = juce::Rectangle<float> (0.0f, 15.0f, (float) getWidth(), (float) getHeight() - 15.0f).reduced (0.5f);
            g.setColour (skc::bg.withAlpha (0.6f));
            g.fillRoundedRectangle (box, 3.0f);
            g.setColour (hover ? skc::brass : skc::border);
            g.drawRoundedRectangle (box, 3.0f, 1.0f);
            for (int side = 0; side < 2; ++side)
            {
                const float x = side == 0 ? box.getX() + 8.0f : box.getRight() - 8.0f, d = side == 0 ? 1.0f : -1.0f, cy = box.getCentreY();
                juce::Path ch;
                ch.startNewSubPath (x + d * 2.5f, cy - 3.5f);
                ch.lineTo (x - d * 1.5f, cy);
                ch.lineTo (x + d * 2.5f, cy + 3.5f);
                g.setColour (hover && ((side == 0) == (hoverX < getWidth() / 3)) ? skc::brass : skc::dim);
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

    //==========================================================================
    // The board of modules on the plate: thirteen chips in three rows. Picking one swaps the big card. A small pip on a chip
    // says that the module holds something (a chain, routes, mods, a rack effect, a switch override).
    class Chips : public juce::Component, public juce::TooltipClient
    {
    public:
        static constexpr int kN = 13;
        std::function<void (int)> onPick;
        std::function<bool (int)> active;
        int selected = 0;

        static const char* name (int i)
        {
            static const char* const n[kN] = { "STRIKE", "BODY", "TAIL", "TEXTURE", "SPELL", "EVOLVE", "VARY", "CHAIN", "RACK", "LANES", "MODS", "SWITCH", "RENDER" };
            return n[i];
        }
        static const char* tip (int i)
        {
            static const char* const t[kN] = {
                "Strike: the first instant (click, burst, thwack, chip blip, grain crack). Its controls fill THE CRAFT card.",
                "Body: the main tone (oscillator, FM, chip arp, formant, or your Feed sample).",
                "Tail: what follows (whoosh, shimmer, rumble).",
                "Texture: the grit around it (crackle, sparkle, fizz, wind, bubbles, electric).",
                "Spell: a name becomes a sound, a rune code is the sound as text, and Hum-to-sound.",
                "Evolve: breed eight new sounds from this one and pick favourites.",
                "Vary: how each hit differs (variation, takes), holding (gate, loop, choke), auto-repeat and the audio trigger.",
                "Chain: up to five follow-up sounds after the main one, or one chain per kit key.",
                "Rack: three slots for your own Summoner FX, after the master.",
                "Lanes: the eight RTPC lanes (automate them from your host) and where each one goes.",
                "Mods: two LFOs, and up to eight sources that move parameters.",
                "Switches: two switches of four states; each state overrides up to eight parameters.",
                "Render: batch, ladder, seamless loop and switch renders to WAV files." };
            return t[i];
        }
        // (row, column, columns in the row) of a chip
        static void place (int i, int& row, int& col, int& cols)
        {
            if (i < 4) { row = 0; col = i; cols = 4; }
            else if (i < 9) { row = 1; col = i - 4; cols = 5; }
            else { row = 2; col = i - 9; cols = 4; }
        }
        juce::Rectangle<float> rectOf (int i) const
        {
            int row, col, cols;
            place (i, row, col, cols);
            const float w = ((float) getWidth() - 3.0f * (float) (cols - 1)) / (float) cols;
            return { (float) col * (w + 3.0f), (float) row * 48.0f, w, 26.0f };
        }
        int indexAt (juce::Point<float> p) const { for (int i = 0; i < kN; ++i) if (rectOf (i).contains (p)) return i; return -1; }

        void paint (juce::Graphics& g) override
        {
            for (int i = 0; i < kN; ++i)
            {
                const auto r = rectOf (i);
                const bool sel = i == selected, hov = i == hover;
                g.setColour (sel ? skc::brass : (hov ? skc::panel.brighter (0.08f) : skc::panel));
                g.fillRoundedRectangle (r, 2.0f);
                g.setColour (sel ? skc::brass : (hov ? skc::text : skc::border));
                g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);
                g.setColour (sel ? skc::bg : (hov ? skc::text : skc::text.withAlpha (0.85f)));
                g.setFont (skc::sans (9.5f, true).withExtraKerningFactor (0.08f));
                g.drawFittedText (name (i), r.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 0.7f);
                if (active && active (i))
                {
                    g.setColour (sel ? skc::bg : skc::spark);
                    g.fillEllipse (r.getRight() - 7.0f, r.getY() + 3.0f, 4.0f, 4.0f);
                }
            }
        }
        void mouseMove (const juce::MouseEvent& e) override { const int i = indexAt (e.position); if (i != hover) { hover = i; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override { const int i = indexAt (e.position); if (i >= 0 && onPick) onPick (i); }
        juce::String getTooltip() override { return hover >= 0 ? juce::String (tip (hover)) : juce::String(); }

    private:
        int hover = -1;
    };

    //==========================================================================
    // The plate's own ground: the kit's map frame, with the captions and two dotted rules.
    class ConjureMap : public ui::MapBase
    {
    public:
        explicit ConjureMap (sk::SkProcessorBase& p) : ui::MapBase (p) {}
        void paint (juce::Graphics& g) override
        {
            beginClip (g);
            g.setColour (skc::border.withAlpha (0.7f));
            for (float y = 14.0f; y < 198.0f; y += 4.0f) { g.fillRect (240.0f, y, 1.0f, 1.5f); g.fillRect (578.0f, y, 1.0f, 1.5f); }
            g.setColour (skc::brass);
            g.setFont (skc::sans (9.5f, true).withExtraKerningFactor (0.18f));
            g.drawText ("EVENT", 14, 9, 120, 14, juce::Justification::centredLeft, false);
            g.drawText ("LAYERS", 584, 9, 120, 14, juce::Justification::centredLeft, false);
            g.drawText ("MAKE", 584, 57, 120, 14, juce::Justification::centredLeft, false);
            g.drawText ("CONTROL AND RENDER", 584, 105, 200, 14, juce::Justification::centredLeft, false);
            endClip (g);
        }
    };

    //==========================================================================
    // One module of the big card (317 x 232): a title and a small tab row at the head, then its controls. Widgets are filed in
    // groups; the tab picks which group shows. Captions belong to one sub-page or to all.
    class ModuleView : public juce::Component
    {
    public:
        struct Cap { juce::String text; juce::Rectangle<int> r; int sub; };
        juce::String title;
        int sub = 0;
        std::vector<std::vector<juce::Component*>> groups;
        std::vector<Btn*> tabBtns;
        std::vector<Cap> caps;

        void showSub (int k)
        {
            sub = groups.empty() ? 0 : juce::jlimit (0, (int) groups.size() - 1, k);
            for (size_t j = 0; j < groups.size(); ++j)
                for (auto* c : groups[j]) c->setVisible ((int) j == sub);
            for (size_t j = 0; j < tabBtns.size(); ++j) { tabBtns[j]->on = (int) j == sub; tabBtns[j]->repaint(); }
            repaint();
        }
        void paint (juce::Graphics& g) override
        {
            if (title.isNotEmpty())
            {
                g.setColour (skc::text);
                g.setFont (skin::cap (14.0f, 0.12f));
                g.drawText (title, 0, 0, 92, 22, juce::Justification::centredLeft, false);
            }
            g.setColour (skc::brass.withAlpha (0.35f));
            g.fillRect (0, 25, getWidth(), 1);
            g.setColour (skc::brass);
            g.setFont (skc::sans (9.5f, true).withExtraKerningFactor (0.14f));
            for (auto& c : caps) if (c.sub < 0 || c.sub == sub) g.drawText (c.text, c.r, juce::Justification::centredLeft, true);
        }
    };

    //==========================================================================
    // A small card's body: a dial (80 high), then three stacked sliders (33 each).
    class DialStack : public juce::Component
    {
    public:
        DialStack (sk::SkProcessorBase& p, int dialParam, std::initializer_list<std::pair<int, const char*>> rows)
        {
            dial = std::make_unique<ui::Knob> (p, dialParam, juce::String());
            addAndMakeVisible (*dial);
            for (const auto& r : rows)
            {
                auto row = std::make_unique<ui::Row> (p, r.first, juce::String (r.second));
                row->setStacked (true);
                addAndMakeVisible (*row);
                items.push_back (std::move (row));
            }
        }
        void resized() override
        {
            dial->setBounds (0, 0, getWidth(), 80);
            int y = 80;
            for (auto& r : items) { r->setBounds (0, y, getWidth(), 30); y += 33; }
        }
    private:
        std::unique_ptr<ui::Knob> dial;
        std::vector<std::unique_ptr<ui::Row>> items;
    };

    //==========================================================================
    // The gear: the rarely used settings.
    class ExtrasPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit ExtrasPanel (sk::SkProcessorBase& p, std::function<void()> onReseed) : proc (p)
        {
            headphones = std::make_unique<ui::ToggleRow> (p, p.headphonesParam(), "Headphones (Binaural)");
            lfe = std::make_unique<ui::Row> (p, p.lfeParam(), "LFE Send");
            lock = std::make_unique<ui::ToggleRow> (p, p.lockParam(), "Lock Randomness (repeatable)");
            reroll = std::make_unique<ui::TextButton> ("RESEED");
            reroll->onClick = std::move (onReseed);
            reroll->setTooltip ("Draw a new random seed: the takes of Variation and the other random choices (the rune code keeps the seed it was made with).");
            int y = 30;
            for (juce::Component* c : { (juce::Component*) headphones.get(), (juce::Component*) lfe.get(), (juce::Component*) lock.get() })
            {
                c->setBounds (14, y, 272, 22);
                addAndMakeVisible (*c);
                y += 26;
            }
            reroll->setBounds (14, y + 2, 272, 26);
            addAndMakeVisible (*reroll);
            y += 2 + 26 + 10;
            caption = y;
            y += 20;
            struct Extra { int param; const char* label; };
            static const Extra extras[] = { { pRoomSize, "Room size" }, { pRoomDecay, "Room decay" }, { pDamp, "Room damping" },
                                            { pCeiling, "Limiter ceiling" }, { pRoot, "Root key" }, { pKitLow, "Kit low key" } };
            for (const auto& e : extras)
            {
                auto row = std::make_unique<ui::Row> (p, e.param, e.label);
                row->setBounds (14, y, 272, 22);
                addAndMakeVisible (*row);
                rows.push_back (std::move (row));
                y += 26;
            }
            setSize (300, y + 8);
            update();
            sk::motion::decorateSliders (*this);
            startTimerHz (5);
        }
        ~ExtrasPanel() override { stopTimer(); }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::panel);
            g.setColour (skc::brass);
            g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.15f));
            g.drawText ("LISTENING & RENDERING", 14, 8, 272, 16, juce::Justification::centredLeft, false);
            g.setFont (skc::sans (9.5f, true).withExtraKerningFactor (0.14f));
            g.drawText ("ROOM, LIMITER AND KEYS", 14, caption, 272, 16, juce::Justification::centredLeft, false);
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
        int caption = 0;
        std::unique_ptr<ui::ToggleRow> headphones, lock;
        std::unique_ptr<ui::Row> lfe;
        std::vector<std::unique_ptr<ui::Row>> rows;
        std::unique_ptr<ui::TextButton> reroll;
    };

    // the small gear on the plate
    class GearButton : public juce::Button
    {
    public:
        GearButton() : juce::Button ("extras") {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto c = getLocalBounds().toFloat().getCentre();
            g.setColour (down ? skc::text : (over ? skc::text.withAlpha (0.9f) : skc::brass));
            for (int i = 0; i < 8; ++i)
            {
                const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi;
                g.drawLine (c.x + 5.0f * std::sin (a), c.y - 5.0f * std::cos (a), c.x + 7.5f * std::sin (a), c.y - 7.5f * std::cos (a), 2.2f);
            }
            g.drawEllipse (c.x - 5.0f, c.y - 5.0f, 10.0f, 10.0f, 1.5f);
            g.drawEllipse (c.x - 2.0f, c.y - 2.0f, 4.0f, 4.0f, 1.1f);
        }
    };

    //==========================================================================
    // The pictures on the three small cards (viewBox 150 x 46). Deterministic, cheap, in the kit's colours; each reads every
    // parameter on its card.
    float n01 (ConjureProcessor& p, int idx)
    {
        const auto& in = p.info (idx);
        return juce::jlimit (0.0f, 1.0f, (p.getParam (idx) - in.lo) / (in.hi - in.lo));
    }
    float m11 (ConjureProcessor& p, int idx) { return juce::jlimit (-1.0f, 1.0f, p.getParam (idx) / 100.0f); }   // a macro, -1..1
    float hsh (int i, float seed) { const float v = std::sin ((float) i * 12.9898f + seed) * 43758.5453f; return v - std::floor (v); }

    void enterArt (juce::Graphics& g, juce::Rectangle<float> box)
    {
        const float s = box.getHeight() / 46.0f;
        g.addTransform (juce::AffineTransform::scale (s).translated (box.getCentreX() - 75.0f * s, box.getY()));
    }

    // THE CHARACTER: Weight = how fat the hit is, Sparkle = glints over it, Grit = ragged tops, Magic = the halo and the colour
    void drawCharacterArt (juce::Graphics& g, juce::Rectangle<float> box, ConjureProcessor& p)
    {
        enterArt (g, box);
        const float w = m11 (p, pWeight), sp = m11 (p, pSparkle), gr = m11 (p, pGrit), mg = m11 (p, pMagic);
        const auto tint = mg >= 0.0f ? skc::brass.interpolatedWith (skc::spark, mg * 0.85f) : skc::brass.interpolatedWith (skc::dim, -mg * 0.8f);
        const float amp = 10.0f + 9.0f * (0.5f + 0.5f * w), bw = 2.2f + 2.2f * (0.5f + 0.5f * w);
        constexpr int n = 24;
        const float x0 = 12.0f, step = (140.0f - x0) / (float) n;
        g.setColour (skc::border);
        g.drawLine (x0 - 4.0f, 23.0f, 146.0f, 23.0f, 1.0f);
        if (std::abs (mg) > 0.05f)
        {
            g.setColour (tint.withAlpha (0.35f));
            const float rr = 3.0f + 10.0f * std::abs (mg);
            g.drawEllipse (x0 - rr, 23.0f - rr, rr * 2.0f, rr * 2.0f, 1.0f);
        }
        for (int i = 0; i < n; ++i)
        {
            const float u = (float) i / (float) n;
            float h = amp * std::exp (-2.6f * u) * (0.72f + 0.28f * std::sin ((float) i * 1.9f + 0.6f));
            if (gr > 0.0f) h *= 1.0f + gr * 0.7f * (hsh (i, 3.1f) - 0.5f);
            h = juce::jmax (1.0f, h);
            g.setColour (tint.withAlpha (0.55f + 0.45f * (1.0f - u)));
            g.fillRect (x0 + step * (float) i, 23.0f - h, bw, h * 2.0f);
            if (gr > 0.2f)
            {
                g.setColour (skc::text.withAlpha (0.5f * gr));
                g.fillRect (x0 + step * (float) i, 23.0f - h - 2.0f * gr * hsh (i, 7.7f), 1.2f, 1.2f);
            }
        }
        const int k = juce::roundToInt (2.0f + 6.0f * (0.5f + 0.5f * sp));
        for (int i = 0; i < k; ++i)
        {
            const float x = 30.0f + 108.0f * hsh (i, 1.7f), y = 5.0f + 11.0f * hsh (i, 5.3f), r = 1.6f + 2.4f * (0.5f + 0.5f * sp) * (0.6f + 0.4f * hsh (i, 9.1f));
            g.setColour (skc::text.withAlpha (0.35f + 0.5f * (0.5f + 0.5f * sp)));
            g.drawLine (x - r, y, x + r, y, 1.0f);
            g.drawLine (x, y - r, x, y + r, 1.0f);
        }
    }

    // THE SPACE: the dry hit at the left, then the room: Size = how far apart the echoes sit and how tall they are, Decay = how long
    // they last, Space = how loud the room is, Occlude = a wall in front that dims what is behind it
    void drawSpaceArt (juce::Graphics& g, juce::Rectangle<float> box, ConjureProcessor& p)
    {
        enterArt (g, box);
        const float size = m11 (p, pSize), dec = m11 (p, pDecay), space = n01 (p, pSpace), occ = n01 (p, pOcclude);
        const float len = 0.35f + 0.65f * (0.5f + 0.5f * dec), gap = 3.4f + 2.6f * (0.5f + 0.5f * size);
        const float wet = 5.0f + 17.0f * space, wallX = 52.0f;
        g.setColour (skc::border);
        g.drawLine (6.0f, 40.0f, 146.0f, 40.0f, 1.0f);
        g.setColour (skc::brass);
        g.fillRect (12.0f, 40.0f - 30.0f, 3.0f, 30.0f);
        for (int i = 0; i < 40; ++i)
        {
            const float x = 20.0f + gap * (float) i;
            if (x > 144.0f) break;
            const float u = (float) i / 40.0f / len;
            if (u >= 1.0f) break;
            float h = wet * std::exp (-3.0f * u) * (0.7f + 0.3f * hsh (i, 2.3f)) * (0.6f + 0.4f * (0.5f + 0.5f * size));
            float a = 0.8f;
            if (x > wallX) { h *= 1.0f - 0.55f * occ; a *= 1.0f - 0.6f * occ; }
            g.setColour (skc::text.withAlpha (a * 0.8f));
            g.fillRect (x, 40.0f - juce::jmax (1.0f, h), 1.8f, juce::jmax (1.0f, h));
        }
        if (occ > 0.03f)
        {
            g.setColour (skc::rust.withAlpha (0.25f + 0.55f * occ));
            g.fillRect (wallX - 1.0f, 8.0f, 2.0f + 3.0f * occ, 32.0f);
        }
    }

    // THE OUTPUT: the tilt line (Tone), a spike at the front (Punch), the whole thing as tall as Gain, and the two speakers (Width)
    void drawOutputArt (juce::Graphics& g, juce::Rectangle<float> box, ConjureProcessor& p)
    {
        enterArt (g, box);
        const float tone = juce::jlimit (-1.0f, 1.0f, p.getParam (pTilt) / 12.0f), punch = n01 (p, pPunch), width = p.getParam (pWidth) / 200.0f;
        const float gain = n01 (p, pGain), scale = 0.45f + 0.75f * gain;
        g.setColour (skc::border);
        g.drawLine (8.0f, 40.0f, 96.0f, 40.0f, 1.0f);
        for (int i = 0; i < 16; ++i)
        {
            const float u = (float) i / 15.0f;
            float h = (13.0f + 5.0f * std::sin ((float) i * 0.9f + 1.0f)) * (1.0f + tone * (u - 0.5f) * 1.5f) * scale;
            if (i < 2) h *= 1.0f + punch * (i == 0 ? 1.1f : 0.5f);
            h = juce::jlimit (1.0f, 36.0f, h);
            g.setColour (skc::brass.withAlpha (0.5f + 0.4f * u));
            g.fillRect (9.0f + 5.4f * (float) i, 40.0f - h, 3.4f, h);
        }
        g.setColour (skc::text.withAlpha (0.8f));
        g.drawLine (8.0f, 23.0f + tone * 10.0f, 96.0f, 23.0f - tone * 10.0f, 1.2f);
        const float cx = 122.0f, dx = 3.0f + 21.0f * width, r = 3.0f + 3.0f * gain;
        g.setColour (skc::border);
        g.drawLine (cx - 24.0f, 30.0f, cx + 24.0f, 30.0f, 1.0f);
        g.setColour (skc::brass);
        g.fillEllipse (cx - dx - r, 30.0f - r, r * 2.0f, r * 2.0f);
        g.fillEllipse (cx + dx - r, 30.0f - r, r * 2.0f, r * 2.0f);
        g.setColour (skc::dim);
        g.setFont (skc::sans (8.5f, true));
        g.drawText ("L", (int) (cx - dx - 6.0f), 10, 12, 10, juce::Justification::centred, false);
        g.drawText ("R", (int) (cx + dx - 6.0f), 10, 12, 10, juce::Justification::centred, false);
    }

    //==========================================================================
    // The module host: all ten views of the big card (317 x 232), and the plate's own widgets (the seal, the event list, the
    // chips, the transport, the keyboard, the read-out and the Era / Mode steppers, which the editor places on the plate).
    class Host : public juce::Component, private juce::Timer
    {
    public:
        static constexpr int kPW = 317, kPH = 232;

        // plate widgets (children of the editor, placed there)
        Seal seal;
        EventCards events;
        Chips chips;
        Strip strip;
        TextBlock readout;
        ChoiceStep eraStep, modeStep;
        std::function<void()> onToast;

        explicit Host (ConjureProcessor& p) : eraStep (p, pEra, "Era"), modeStep (p, pMode, "Mode"), proc (p)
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
            wireStrip();
            layoutAll();
            hideDynamic();
            for (auto& v : views) v.showSub (0);
            chips.active = [this] (int i) { return moduleActive (i); };
            chips.onPick = [this] (int i) { selectModule (i); };
            selectModule (1);
            startTimerHz (20);
        }

        ~Host() override
        {
            stopTimer();
            cancelRender = true;
            if (worker.joinable()) worker.join();
        }

        // the chip picked on the plate: 0..3 are the four layers, then Spell, Evolve, Vary, Chain, Rack, Lanes, Mods, Switch, Render
        void selectModule (int m)
        {
            static const int pageOf[Chips::kN] = { pgLayers, pgLayers, pgLayers, pgLayers, pgSummon, pgEvolve, pgVary, pgChain, pgRack, pgRtpc, pgMod, pgSwitch, pgRender };
            module = juce::jlimit (0, Chips::kN - 1, m);
            chips.selected = module;
            chips.repaint();
            if (module < kLayers) selectLayer (module);
            showPage (pageOf[module]);
        }

        // a short message for the toast over the footer
        const juce::String& message() const { return msg; }
        const Dsp::View* viewPtr() const { return haveView ? &lastView : nullptr; }

        void resized() override { for (auto& v : views) v.setBounds (getLocalBounds()); }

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

        struct Bind { Bar* bar = nullptr; Pick* pick = nullptr; int param = 0; bool relabel = true; };

        void hover (const juce::String& s, int extraTicks = 0)      // a short message (the toast over the footer)
        {
            if (s.isEmpty()) return;
            msg = s; msgAge = -extraTicks;
            if (onToast) onToast();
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
            // 1.10.5: the note starts a moment after the call, so the preset or setting that was just changed has
            // reached the engine first (it used to play the old sound for a hit)
            juce::Timer::callAfterDelay (kSettleMs, [this, note, ms, safe = juce::Component::SafePointer<Host> (this)]
            {
                if (safe == nullptr) return;
                proc.postEvent (2, (float) note, 100.0f);
                juce::Timer::callAfterDelay (ms, [this, note, safe2 = juce::Component::SafePointer<Host> (this)] { if (safe2 != nullptr) proc.postEvent (3, (float) note); });
            });
        }
        static constexpr int kSettleMs = 90;
        // plays one layer alone (the Layers view)
        void playLayer (int layer, int ms = 450)
        {
            const bool kit = proc.getParam (pMode) > 0.5f;
            const int note = kit ? (int) std::lround (proc.getParam (pKitLow)) : (int) std::lround (proc.getParam (pRoot));
            juce::Timer::callAfterDelay (kSettleMs, [this, layer, note, ms, safe = juce::Component::SafePointer<Host> (this)]
            {
                if (safe == nullptr) return;
                proc.postEvent (41, (float) layer, (float) note);
                juce::Timer::callAfterDelay (ms, [this, note, safe2 = juce::Component::SafePointer<Host> (this)] { if (safe2 != nullptr) proc.postEvent (3, (float) note); });
            });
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
            binds.push_back ({ b, nullptr, param });
            b->onChange = [this, bi] (float v) { setParam (binds[(size_t) bi].param, v); };
            return b;
        }
        Pick* pc (int pg, int param, const juce::String& label, bool byRole = false)
        {
            auto* p = make<Pick> (pg, label);
            const int bi = (int) binds.size();
            binds.push_back ({ nullptr, p, param });
            p->help = proc.paramHelp (param);
            p->text = [this, bi] { const auto& inf = proc.info (binds[(size_t) bi].param); return juce::String (inf.choices[juce::jlimit (0, inf.numChoices - 1, (int) std::lround (proc.getParam (binds[(size_t) bi].param)))]); };
            p->build = [this, bi, byRole] (juce::PopupMenu& m)
            {
                const auto& inf = proc.info (binds[(size_t) bi].param);
                const int cur = (int) std::lround (proc.getParam (binds[(size_t) bi].param));
                int lastRole = -1;
                juce::PopupMenu more;   // 1.11: the menu leads with twelve essential generators; the other seven wait under "More generators" (what a layer plays now always shows)
                static const bool essential[gCount] = { true, true, true, true, false, false, true, true, false, true, true, true, true, false, true, false, true, false, true, false };
                for (int i = 0; i < inf.numChoices; ++i)
                {
                    if (byRole && i > 0 && i < gCount && ! essential[i] && i != cur) { more.addItem (i + 1, inf.choices[i], true, false); continue; }
                    if (byRole && i > 0)
                    {
                        const int role = (int) roleOf (i);
                        if (role != lastRole) { m.addSeparator(); m.addSectionHeader (kRoles[role]); lastRole = role; }
                    }
                    m.addItem (i + 1, inf.choices[i], true, i == cur);
                }
                if (more.getNumItems() > 0) { m.addSeparator(); m.addSubMenu ("More generators", more); }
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
            binds.push_back ({ b, nullptr, param, false });
            b->onChange = [this, bi] (float v) { setParam (binds[(size_t) bi].param, v); };
            return b;
        }

        //-------------------------------------------------------------------- Summon: the seal and the event list (on the plate), the Spell view
        void buildSummon()
        {
            seal.view = &lastView;
            seal.haveView = &haveView;
            seal.macro = [this] (int i) { static const int mp[6] = { pWeight, pSparkle, pGrit, pSize, pDecay, pMagic }; return proc.getParam (mp[i]) / 100.0f; };
            // a Loop sound latches: one click starts it, the next stops it
            seal.onDown = [this] { const bool loop = proc.getParam (pLoop) > 0.5f; setParam (pTrigger, loop && proc.getParam (pTrigger) > 0.5f ? 0.0f : 1.0f); };
            seal.onUp = [this] { if (proc.getParam (pLoop) < 0.5f) setParam (pTrigger, 0.0f); };
            events.current = [this] { const int i = proc.getPresetIndex() - 1; return (i >= 0 && i < kPresetsPerEvent * evCount) ? i / kPresetsPerEvent : -1; };
            events.pick = [this] (int e) { proc.applyPreset (eventPreset (e)); playNote(); };
            readout.plain = true;
            views[pgSummon].title = "SPELL";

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
            make1->help = "Write the code for this sound (and the seed that decides its takes).";
            make1->onClick = [this]
            {
                const auto v = allParams();
                runeBox->setText (juce::String (rune::encode (v.data(), proc.currentSeed())), false);       // the seed that decides the takes
            };
            auto* copy = make<Btn> (pgSummon, juce::String ("Copy"));
            copy->help = "Copy the code to the clipboard.";
            copy->onClick = [this] { juce::SystemClipboard::copyTextToClipboard (runeBox->getText()); hover ("Code copied."); };
            auto* load = make<Btn> (pgSummon, juce::String ("Load"));
            load->help = "Read the code above and load that sound (and its seed), then play it.";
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
            layerPlayBtn = make<Btn> (pgLayers, juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xb6")));
            layerPlayBtn->help = "Play this layer alone.";
            layerPlayBtn->onClick = [this] { playLayer (layer); };
            tabsFor (pgLayers, { "BASIC", "MORE", "FX" }, 92);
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
                fxPick[s]->labelW = 40;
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
            views[pgLayers].title = juce::String (kRoles[l]).toUpperCase();
            views[pgLayers].repaint();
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
            views[pgVary].title = "VARIATION";
            tabsFor (pgVary, { "VARY", "HOLD", "AUTO" }, 100);
        }

        //-------------------------------------------------------------------- Evolve
        void buildEvolve()
        {
            evolveNote = make<TextBlock> (3);
            evolveNote->plain = true;
            evolveNote->text = "Eight new sounds bred from this one, from subtle to wild. Click a tile to hear it and load it; its star pins it as a second parent for the next Evolve. Undo in your host brings the old sound back.";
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
            chainNote->plain = true;
            views[pgChain].title = "CHAIN";
            chainMinus = make<Btn> (4, juce::String ("-"));
            chainPlus = make<Btn> (4, juce::String ("+"));
            chainMinus->help = "Remove the last follow-up.";
            chainPlus->help = "Add a follow-up sound.";
            for (int i = 0; i < kChainMax; ++i)
            {
                chainStep[i] = make<Btn> (4, juce::String (i + 1));
                chainStep[i]->help = "Edit follow-up " + juce::String (i + 1) + ". Steps that are off are dim; + adds one.";
                chainStep[i]->onClick = [this, i] { chainSel = i; showChainStep(); };
            }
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
                row.pick = make<Pick> (4, "Step " + juce::String (i + 1));
                row.pick->labelW = 50;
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
            views[pgRtpc].title = "LANES";
            tabsFor (pgRtpc, { "LEVELS", "ROUTES" }, 82);
            for (int k = 0; k < kLanes; ++k)
            {
                auto* kn = pb (5, laneParam (k), laneName (k));
                kn->stacked = true;
                kn->help += "  Right-click the name to rename the lane.";
                kn->onRightClick = [this, k] { renameLane (k); };
                laneKnobs.push_back (kn);
            }
            routeHint = make<TextBlock> (5);
            routeHint->plain = true;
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
            views[pgMod].title = "MODS";
            tabsFor (pgMod, { "LFOS", "LIST" }, 70);
            lfoItems = { pb (pgMod, pLfo1Rate, "LFO 1 rate"), pc (pgMod, pLfo1Shape, "LFO 1 shape"), pb (pgMod, pLfo2Rate, "LFO 2 rate"), pc (pgMod, pLfo2Shape, "LFO 2 shape") };
            meters = make<SourceMeters> (pgMod);
            meters->view = &lastView;
            modHint = make<TextBlock> (pgMod);
            modHint->plain = true;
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
            views[pgSwitch].title = "SWITCHES";
            tabsFor (pgSwitch, { "A", "B" }, 100);
            const juce::String switchHelp = "A switch has four states; each state replaces up to eight parameters (a generator, an FX, a macro...). Pick the state with the buttons (or automate Switch A / B). Learn: press it, change the sound until this state is right, press it again; the changes become the state's overrides and the sound goes back to how it was. Names fills all four states with a starting point made from the current sound.";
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
                    col.state[st]->help = "Use this state of the switch (you can also automate Switch A / B from your host). " + switchHelp;
                }
                col.learn = make<Btn> (pgSwitch, juce::String ("Learn"));
                col.learn->help = switchHelp;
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
            views[pgRack].title = "RACK";
            tabsFor (pgRack, { "SLOT 1", "SLOT 2", "SLOT 3" }, 62);
            rackHint = make<TextBlock> (pgRack);
            rackHint->plain = true;
            rackHint->text = "Pick one of your Summoner FX in a slot. Its controls appear here. The Rack processes the front pair only.";
            for (int s = 0; s < rack::kSlots; ++s)
            {
                auto& col = rackCols[s];
                col.entry = make<Pick> (pgRack, juce::String());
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
                col.preset = make<Pick> (pgRack, juce::String());
                col.preset->text = [] { return juce::String ("Preset..."); };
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
            captionName = make<TextBlock> (pgRender); captionName->plain = true; captionName->text = "File name ({nn} = take)";
            captionSound = make<TextBlock> (pgRender); captionSound->plain = true; captionSound->text = "Sound name ({name})";
            renderProgress = make<ProgressBar> (pgRender); renderProgress->value = &progress;
            views[pgRender].title = "RENDER";
            tabsFor (pgRender, { "BATCH", "FORMAT", "OTHER" }, 92);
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
            refreshAll();
            if (haveView) timerCallback();
            repaint();
        }

        // a sub-page tab changed
        void subChanged()
        {
            hideDynamic();
            refreshAll();
            if (haveView) timerCallback();
        }

        // the small tab row of a view: one tab per sub-page, drawn after the title
        void tabsFor (int pg, std::initializer_list<const char*> names, int x0)
        {
            auto& v = views[(size_t) pg];
            v.groups.assign (names.size(), {});
            int x = x0, i = 0;
            for (auto* n : names)
            {
                auto* b = make<Btn> (pg, juce::String (n));
                const int w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (grimoire::display (12.5f), juce::String (n))) + 18;
                b->setBounds (x, 0, w, 22);
                b->onClick = [this, pg, i] { views[(size_t) pg].showSub (i); subChanged(); };
                v.tabBtns.push_back (b);
                x += w + 4;
                ++i;
            }
        }
        // widgets of one sub-page
        void grp (int pg, int k, std::initializer_list<juce::Component*> cs)
        {
            auto& v = views[(size_t) pg];
            if ((int) v.groups.size() <= k) v.groups.resize ((size_t) k + 1);
            for (auto* c : cs) v.groups[(size_t) k].push_back (c);
        }
        void cap (int pg, int sub, const juce::String& text, int x, int y, int w) { views[(size_t) pg].caps.push_back ({ text, { x, y, w, 14 }, sub }); }

        static void at (juce::Component* c, int x, int y, int w, int h) { c->setBounds (x, y, w, h); }
        Bar* lk (int local) { for (auto& k : layerKnobs) if (k.local == local) return k.knob; return nullptr; }

        // Show only the chain step being edited (the five steps share one place)
        void showChainStep()
        {
            chainSel = juce::jlimit (0, (int) kChainMax - 1, chainSel);
            for (int i = 0; i < kChainMax; ++i)
            {
                auto& r = chainRows[i];
                for (auto* c : { (juce::Component*) r.pick, (juce::Component*) r.delay, (juce::Component*) r.semis, (juce::Component*) r.gain, (juce::Component*) r.chance })
                    c->setVisible (i == chainSel);
                chainStep[i]->on = (i == chainSel);
                chainStep[i]->repaint();
            }
        }

        // every widget has its place once; nothing moves between views. Coordinates are in the big card (317 x 232): the head
        // (title, tabs) is the top 25 px, the body starts at y = 30.
        void layoutAll()
        {
            constexpr int W = kPW, C1 = 0, C2 = 163, CW = 154;

            //---------------- SPELL: a name, Hum, a rune code
            cap (pgSummon, -1, "A NAME BECOMES A SOUND", 0, 30, W);
            at (nameBox, 0, 46, 226, 26);
            at (summonButtons[0], 232, 46, 85, 26);                 // Cast
            nameBox->setIndents (8, 4);
            cap (pgSummon, -1, "HUM-TO-SOUND", 0, 82, W);
            at (humBtn, 0, 98, W, 26);
            cap (pgSummon, -1, "RUNE CODE: THE SOUND AS TEXT", 0, 134, W);
            at (runeBox, 0, 150, W, 48);
            runeBox->setIndents (6, 4);
            at (summonButtons[1], 0, 204, 100, 24);                 // Make
            at (summonButtons[2], 108, 204, 100, 24);               // Copy
            at (summonButtons[3], 217, 204, 100, 24);               // Load

            //---------------- LAYER: BASIC | MORE | FX
            at (layerPlayBtn, W - 30, 0, 30, 22);
            for (auto& k : layerKnobs) k.knob->stacked = true;
            layerGen->stacked = layerFType->stacked = true;
            layerGen->label = "Generator"; layerFType->label = "Filter";
            auto cell = [&] (juce::Component* c, int col, int row) { at (c, col == 0 ? C1 : C2, 30 + row * 33, CW, c == layerGen || c == layerFType ? 32 : 31); };
            // BASIC: what it is, and how it is filtered
            cell (layerGen, 0, 0); cell (lk (lP1), 0, 1); cell (lk (lP2), 0, 2); cell (lk (lPitch), 0, 3); cell (lk (lLevel), 0, 4); cell (lk (lPan), 0, 5);
            cell (layerFType, 1, 0); cell (lk (lCutoff), 1, 1); cell (lk (lRes), 1, 2); cell (lk (lLength), 1, 3); cell (lk (lAttack), 1, 4); cell (lk (lDelay), 1, 5);
            grp (pgLayers, 0, { layerGen, lk (lP1), lk (lP2), lk (lPitch), lk (lLevel), lk (lPan), layerFType, lk (lCutoff), lk (lRes), lk (lLength), lk (lAttack), lk (lDelay) });
            // MORE: the curves, the pitch and filter envelopes, key follow, the Feed sample
            cell (lk (lCurve), 0, 0); cell (lk (lPenvSemis), 0, 1); cell (lk (lPenvMs), 0, 2);
            at (layerKey, C1, 30 + 3 * 33 + 4, CW, 22);
            cell (lk (lFenv), 1, 0); cell (lk (lDepth), 1, 1);
            cap (pgLayers, 1, "FEED: YOUR OWN SAMPLE", C2, 30 + 2 * 33 + 6, CW);
            at (feedRec, C2, 30 + 2 * 33 + 22, 74, 26);
            at (feedLoad, C2 + 80, 30 + 2 * 33 + 22, 74, 26);
            grp (pgLayers, 1, { lk (lCurve), lk (lPenvSemis), lk (lPenvMs), layerKey, lk (lFenv), lk (lDepth), feedRec, feedLoad });
            // FX: four slots of two lines (the effect and its mix, then A and B)
            for (int s = 0; s < kFx; ++s)
            {
                const int y = 30 + s * 50;
                for (int k = 0; k < 2; ++k) fxBars[s][k]->labelW = 22;
                fxBars[s][2]->labelW = 34;
                for (int k = 0; k < 3; ++k) fxBars[s][k]->valueW = 42;
                at (fxPick[s], 0, y, 154, 22);
                at (fxBars[s][2], 160, y, 157, 22);
                at (fxBars[s][0], 0, y + 24, 154, 22);
                at (fxBars[s][1], 160, y + 24, 157, 22);
                grp (pgLayers, 2, { fxPick[s], fxBars[s][0], fxBars[s][1], fxBars[s][2] });
            }

            //---------------- VARY: VARY | HOLD | AUTO
            for (int i = 0; i < 8; ++i) at (varyItems[(size_t) i], 0, 30 + i * 25, W, 22);
            for (int i = 0; i < 5; ++i) at (varyItems[(size_t) (8 + i)], 0, 30 + i * 25, W, 22);
            for (int i = 0; i < 6; ++i) at (varyItems[(size_t) (13 + i)], 0, 30 + i * 25, W, 22);
            for (int i = 0; i < 8; ++i) grp (pgVary, 0, { varyItems[(size_t) i] });
            for (int i = 8; i < 13; ++i) grp (pgVary, 1, { varyItems[(size_t) i] });
            for (int i = 13; i < 19; ++i) grp (pgVary, 2, { varyItems[(size_t) i] });

            //---------------- EVOLVE: the button, the pin, eight tiles, a note (no title: the buttons stand at the head)
            at (evolveButtons[0], 0, 0, 120, 22);
            at (evolveButtons[1], 128, 0, 90, 22);
            for (int i = 0; i < 8; ++i) at (tiles[(size_t) i], (i % 4) * 81, 31 + (i / 4) * 70, 74, 64);
            at (evolveNote, 0, 170, W, 60);

            //---------------- CHAIN: length, which chain, the five steps, the step being edited
            at (chainMinus, W - 66, 0, 32, 22);
            at (chainPlus, W - 30, 0, 30, 22);
            at (chainWhich, 0, 30, W, 22);
            for (int i = 0; i < kChainMax; ++i) at (chainStep[i], i * 65, 58, 57, 24);
            for (int i = 0; i < kChainMax; ++i)
            {
                auto& r = chainRows[i];
                at (r.pick, 0, 88, W, 22);
                at (r.delay, C1, 116, CW, 31); at (r.semis, C2, 116, CW, 31);
                at (r.gain, C1, 149, CW, 31); at (r.chance, C2, 149, CW, 31);
            }
            at (chainNote, 0, 184, W, 46);
            showChainStep();

            //---------------- RACK: three slots (the controls scroll)
            rackHint->centred = true;
            at (rackHint, 0, 86, W, 80);
            for (int s = 0; s < rack::kSlots; ++s)
            {
                auto& c = rackCols[s];
                at (c.entry, 0, 31, 204, 22);
                at (c.preset, 210, 31, 107, 22);
                views[pgRack].addAndMakeVisible (rackVp[s]);
                rackVp[s].setViewedComponent (&rackBox[s], false);
                rackVp[s].setScrollBarsShown (true, false);
                rackVp[s].setScrollBarThickness (8);
                at (&rackVp[s], 0, 58, W, 172);
                rackBox[s].setSize (W - 10, rack::kMaxParams * 24);
                for (int i = 0; i < rack::kMaxParams; ++i)
                {
                    rackBox[s].addAndMakeVisible (c.bars[i]);
                    c.bars[i]->labelW = 100; c.bars[i]->valueW = 56;
                    at (c.bars[i], 0, i * 24, W - 14, 22);
                }
                grp (pgRack, s, { c.entry, c.preset, &rackVp[s] });
            }
            views[pgRack].addAndMakeVisible (*rackHint);        // (on top of the viewports)
            rackHint->toFront (false);

            //---------------- LANES: LEVELS (eight lanes) | ROUTES
            for (int k = 0; k < kLanes; ++k)
            {
                at (laneKnobs[(size_t) k], (k / 4) * C2, 30 + (k % 4) * 34, CW, 31);
                grp (pgRtpc, 0, { laneKnobs[(size_t) k] });
            }
            cap (pgRtpc, 0, "AUTOMATE THE LANES FROM YOUR HOST (RTPC 1-8)", 0, 172, W);
            cap (pgRtpc, 0, "RIGHT-CLICK A NAME TO RENAME THE LANE", 0, 188, W);
            at (addRoute, W - 80, 0, 80, 22);
            views[pgRtpc].addAndMakeVisible (routeVp);
            routeVp.setViewedComponent (&routeBox, false);
            routeVp.setScrollBarsShown (true, false);
            routeVp.setScrollBarThickness (8);
            at (&routeVp, 0, 30, W, 200);
            routeBox.setSize (W - 10, kRoutes * 52);
            for (int i = 0; i < kRoutes; ++i)
            {
                auto& r = routeRows[i];
                for (auto* c : { (juce::Component*) r.lane, (juce::Component*) r.target, (juce::Component*) r.lo, (juce::Component*) r.hi, (juce::Component*) r.curve, (juce::Component*) r.remove })
                    routeBox.addAndMakeVisible (c);
                const int y = i * 52;
                r.lo->labelW = 34; r.hi->labelW = 22; r.lo->valueW = r.hi->valueW = 40;
                at (r.lane, 0, y, 58, 22); at (r.target, 62, y, 150, 22); at (r.curve, 216, y, 87, 22);
                at (r.lo, 0, y + 24, 138, 22); at (r.hi, 142, y + 24, 127, 22); at (r.remove, 273, y + 24, 30, 22);
            }
            routeHint->centred = true;
            at (routeHint, 0, 80, W, 60);
            views[pgRtpc].addAndMakeVisible (*routeHint);
            grp (pgRtpc, 1, { addRoute, &routeVp });

            //---------------- MODS: LFOS (two LFOs and the sources) | LIST
            for (int i = 0; i < 4; ++i) at (lfoItems[(size_t) i], 0, 30 + i * 25, W, 22);
            cap (pgMod, 0, "SOURCES RIGHT NOW", 0, 134, W);
            at (meters, 0, 150, W, 82);
            grp (pgMod, 0, { lfoItems[0], lfoItems[1], lfoItems[2], lfoItems[3], meters });
            at (addMod, W - 80, 0, 80, 22);
            views[pgMod].addAndMakeVisible (modVp);
            modVp.setViewedComponent (&modBox, false);
            modVp.setScrollBarsShown (true, false);
            modVp.setScrollBarThickness (8);
            at (&modVp, 0, 30, W, 200);
            modBox.setSize (W - 10, kMods * 52);
            for (int i = 0; i < kMods; ++i)
            {
                auto& r = modRows[i];
                for (auto* c : { (juce::Component*) r.source, (juce::Component*) r.target, (juce::Component*) r.amount, (juce::Component*) r.curve, (juce::Component*) r.remove })
                    modBox.addAndMakeVisible (c);
                const int y = i * 52;
                r.amount->labelW = 56;
                at (r.source, 0, y, 96, 22); at (r.target, 100, y, 163, 22); at (r.remove, 269, y, 34, 22);
                at (r.amount, 0, y + 24, 196, 22); at (r.curve, 202, y + 24, 101, 22);
            }
            modHint->centred = true;
            at (modHint, 0, 80, W, 60);
            views[pgMod].addAndMakeVisible (*modHint);
            grp (pgMod, 1, { addMod, &modVp });

            //---------------- SWITCHES: A | B (names and Learn, four states, eight overrides that scroll)
            for (int sw = 0; sw < kSwitches; ++sw)
            {
                auto& c = swCols[sw];
                at (c.names, 0, 30, 205, 22);
                at (c.learn, 211, 30, 106, 22);
                for (int st = 0; st < kSwStates; ++st) at (c.state[st], st * 80, 58, 77, 24);
                views[pgSwitch].addAndMakeVisible (swVp[sw]);
                swVp[sw].setViewedComponent (&swBox[sw], false);
                swVp[sw].setScrollBarsShown (true, false);
                swVp[sw].setScrollBarThickness (8);
                at (&swVp[sw], 0, 88, W, 142);
                swBox[sw].setSize (W - 10, kSwOver * 24);
                for (int i = 0; i < kSwOver; ++i)
                {
                    swBox[sw].addAndMakeVisible (c.rows[i].target);
                    swBox[sw].addAndMakeVisible (c.rows[i].value);
                    at (c.rows[i].target, 0, i * 24, 128, 22);
                    at (c.rows[i].value, 132, i * 24, W - 10 - 132, 22);
                }
                grp (pgSwitch, sw, { c.names, c.learn, c.state[0], c.state[1], c.state[2], c.state[3], &swVp[sw] });
            }

            //---------------- RENDER: BATCH | FORMAT | OTHER (the progress bar and Cancel stay in view)
            at (cancelBtn, W - 90, 188, 90, 26);
            at (renderProgress, 0, 222, W, 8);
            // BATCH
            at (folderBtn, 0, 30, W, 24);
            at (captionName, C1, 58, CW, 14); at (captionSound, C2, 58, CW, 14);
            at (nameTemplate, C1, 73, CW, 26); at (soundName, C2, 73, CW, 26);
            Bar* rb[5] = { knobCount, knobSeed, knobPeak, knobTrim, knobFade };
            for (auto* b : rb) b->stacked = true;
            at (rb[0], C1, 106, CW, 31); at (rb[1], C2, 106, CW, 31);
            at (renderBtn, 0, 150, 200, 30);
            nameTemplate->setIndents (6, 4); soundName->setIndents (6, 4);
            grp (pgRender, 0, { folderBtn, captionName, captionSound, nameTemplate, soundName, rb[0], rb[1], renderBtn });
            // FORMAT
            for (auto* p : renderPicks) p->stacked = true;
            renderPicks[0]->label = "Sample rate"; renderPicks[1]->label = "Bit depth"; renderPicks[2]->label = "Channels"; renderPicks[3]->label = "Level";
            at (renderPicks[0], C1, 30, CW, 32); at (renderPicks[1], C2, 30, CW, 32);
            at (renderPicks[2], C1, 63, CW, 32); at (renderPicks[3], C2, 63, CW, 32);
            at (rb[2], C1, 96, CW, 31); at (rb[3], C2, 96, CW, 31);
            at (rb[4], C1, 129, CW, 31);
            grp (pgRender, 1, { renderPicks[0], renderPicks[1], renderPicks[2], renderPicks[3], rb[2], rb[3], rb[4] });
            // OTHER: ladder, loop, switches
            cap (pgRender, 2, "LADDER: ONE LANE AT 0 / 25 / 50 / 75 / 100 %", 0, 30, W);
            ladderLane->labelW = 40;
            at (ladderLane, C1, 48, CW, 26);
            at (ladderBtn, C2, 48, CW, 26);
            cap (pgRender, 2, "SEAMLESS LOOP, AND EVERY SWITCH STATE", 0, 92, W);
            knobLoopLen->stacked = knobLoopFade->stacked = true;
            at (knobLoopLen, C1, 110, CW, 31); at (knobLoopFade, C2, 110, CW, 31);
            at (loopBtn, C1, 148, CW, 28);
            at (switchBtn, C2, 148, CW, 28);
            grp (pgRender, 2, { ladderLane, ladderBtn, knobLoopLen, knobLoopFade, loopBtn, switchBtn });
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
            addRoute->setVisible (false);
            addMod->setVisible (false);
        }

        //======================================================================
        void refreshAll()
        {
            for (auto& b : binds)
            {
                const float v = proc.getParam (b.param);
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
            seal.loopOn = haveView && lastView.loopOn;
            if (juce::SpinLock::ScopedTryLockType l (resultLock); l.isLocked() && pendingResult.isNotEmpty())
            {
                resultText = pendingResult; pendingResult = {};
                hover (resultText, 160);
            }
            if (msg.isNotEmpty() && ++msgAge > 100 && ! proc.isRecording()) { msg = {}; if (onToast) onToast(); }
            refreshAll();
            strip.tick (proc.getParam (pLoop) > 0.5f, haveView && lastView.voices > 0, haveView && lastView.loopOn);
            if (haveView)
            {
                strip.keys.kit = proc.getParam (pMode) > 0.5f;
                strip.keys.kitLow = (int) std::lround (proc.getParam (pKitLow));
            }
            // the plate
            events.repaint();
            chips.repaint();
            eraStep.repaint();
            modeStep.repaint();
            if (haveView) readout.set ("take " + juce::String (lastView.take) + "\nvoices " + juce::String (lastView.voices) + "\nseed " + juce::String ((int) lastView.seed)
                                       + (lastView.loopOn ? "\nLOOP playing" : juce::String()));
            // the big card, by module
            auto& cv = views[(size_t) page];
            if (page == pgChain && haveView)
            {
                chainWhich->repaint();
                if (chainNoteFor != chainKey)
                {
                    chainNoteFor = chainKey;
                    chainNote->set (chainKey < 0 ? "More sounds after the main one: a chest creaks, latches, coins sparkle. Each follow-up is a preset or a snapshot of this sound (Chromatic mode)."
                                                 : "Kit mode: this key's own chain. Each follow-up is another kit key played after a delay (it does not start its own chain).");
                }
                for (int i = 0; i < kChainMax; ++i)
                {
                    auto& r = chainRows[i];
                    const bool live = i < chainLength();
                    for (auto* c : { (juce::Component*) r.pick, (juce::Component*) r.delay, (juce::Component*) r.semis, (juce::Component*) r.gain, (juce::Component*) r.chance })
                        c->setAlpha (live ? 1.0f : 0.4f);
                    if (chainStep[i]->getAlpha() != (live ? 1.0f : 0.45f)) chainStep[i]->setAlpha (live ? 1.0f : 0.45f);
                    const ChainStep& cs = chainStepShown (i);
                    if (! r.delay->isDragging()) r.delay->setValue (cs.delayMs);
                    if (! r.semis->isDragging()) r.semis->setValue (cs.semis);
                    if (! r.gain->isDragging()) r.gain->setValue (cs.gainDb);
                    if (! r.chance->isDragging()) r.chance->setValue (cs.chance);
                    r.pick->repaint();
                }
            }
            if (page == pgRtpc && haveView)
            {
                for (int k = 0; k < kLanes; ++k) laneKnobs[(size_t) k]->label = laneName (k);
                const bool routesShown = cv.sub == 1;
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
                addRoute->setVisible (routesShown && lastView.routeN < kRoutes);
                routeHint->setVisible (routesShown && lastView.routeN == 0);
            }
            if (page == pgMod && haveView)
            {
                const bool listShown = cv.sub == 1;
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
                addMod->setVisible (listShown && lastView.mods.n < kMods);
                modHint->setVisible (listShown && lastView.mods.n == 0);
                if (! listShown) meters->repaint();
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
                    c.preset->setVisible (e >= 0 && cv.sub == s);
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
            }
        }

        // a pip on a chip: the module holds something
        bool moduleActive (int i) const
        {
            if (! haveView) return false;
            switch (i)
            {
                case 7:  return lastView.chainN > 0;
                case 8:  { for (int s = 0; s < rack::kSlots; ++s) if (lastView.rack.entry[s] >= 0) return true; return false; }
                case 9:  return lastView.routeN > 0;
                case 10: return lastView.mods.n > 0;
                case 11: { for (int sw = 0; sw < kSwitches; ++sw) for (int st = 0; st < kSwStates; ++st) for (int k = 0; k < kSwOver; ++k) if (lastView.sw.o[sw][st][k].param >= 0) return true; return false; }
                default: return false;
            }
        }

        //======================================================================
        ConjureProcessor& proc;
        int page = 0, layer = 1, module = 1, msgAge = 0;
        juce::String msg;
        std::array<ModuleView, kViews> views;
        juce::Viewport routeVp, modVp, rackVp[rack::kSlots], swVp[kSwitches];
        juce::Component routeBox, modBox, rackBox[rack::kSlots], swBox[kSwitches];
        juce::OwnedArray<juce::Component> owned;
        std::vector<Bind> binds;

        Dsp::View lastView {};
        bool haveView = false;

        // Spell
        TextBlock *routeHint = nullptr, *modHint = nullptr, *rackHint = nullptr, *evolveNote = nullptr, *chainNote = nullptr,
                  *captionName = nullptr, *captionSound = nullptr;
        juce::TextEditor *nameBox = nullptr, *runeBox = nullptr;
        std::vector<Btn*> summonButtons;
        Btn* humBtn = nullptr;
        int recFor = 0;                       // who is recording the input: 0 nobody, 1 Hum, 2 the Feed sample
        // Layers
        Btn *feedRec = nullptr, *feedLoad = nullptr, *layerPlayBtn = nullptr;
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
        Btn *chainMinus = nullptr, *chainPlus = nullptr, *chainStep[kChainMax] = {};
        int chainSel = 0;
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
                           { "CONJURE" }, sk::ui::Emblem::rune, 3, "BOOK II", 2, 5 }),
              typed (p), map (p)
        {
            setMap (map);

            // ---- the cards of the row (74 px of header and picture, a 179 px body, a 46 px foot). The module host comes first
            // so that the plate's widgets exist, but the big card is the last one of the row.
            auto art = [this] (void (*fn) (juce::Graphics&, juce::Rectangle<float>, ConjureProcessor&))
            {
                return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, fn] (juce::Graphics& g, juce::Rectangle<float> box) { fn (g, box, typed); });
            };

            wideCard (0, "THE CHARACTER", "weight, glint and bite", art (drawCharacterArt));
            custom (0, std::make_unique<DialStack> (p, pWeight, std::initializer_list<std::pair<int, const char*>> { { pSparkle, "Sparkle" }, { pGrit, "Grit" }, { pMagic, "Magic" } }), 179);

            wideCard (0, "THE SPACE", "how big it rings", art (drawSpaceArt));
            custom (0, std::make_unique<DialStack> (p, pSize, std::initializer_list<std::pair<int, const char*>> { { pDecay, "Decay" }, { pSpace, "Space" }, { pOcclude, "Occlude" } }), 179);

            wideCard (0, "THE OUTPUT", "tone, punch, level", art (drawOutputArt));
            custom (0, std::make_unique<DialStack> (p, pGain, std::initializer_list<std::pair<int, const char*>> { { pTilt, "Tone" }, { pPunch, "Punch" }, { pWidth, "Width" } }), 179);

            // the big card takes two units: the module picked on the plate
            wideCard (0, "THE CRAFT", "pick a part on the plate", {}, 2);
            host = custom (0, std::make_unique<Host> (p), Host::kPH);
            host->setBounds (host->getBounds().withY (26).withHeight (Host::kPH));

            // ---- the plate (860 x 212): Event, Era and Mode at the left; the seal, the read-out and the keyboard in the middle;
            // the chips and the transport at the right; the gear in the corner
            put (host->events, { 14, 28, 224, 135 });
            put (host->eraStep, { 14, 172, 108, 34 });
            put (host->modeStep, { 130, 172, 108, 34 });
            put (host->seal, { 244, 0, 330, 176 });
            put (host->readout, { 248, 36, 80, 62 });
            put (host->strip.keys, { 250, 178, 320, 28 });
            put (host->chips, { 584, 24, 262, 122 });
            put (host->strip, { 584, 170, 262, 30 });
            gear = std::make_unique<GearButton>();
            gear->setTooltip ("More: headphones (binaural), LFE send, Lock Randomness, RESEED, the room, the limiter ceiling and the keys.");
            gear->onClick = [this] { openExtras(); };
            put (*gear, { 836, 1, 20, 17 });

            host->onToast = [this] { repaint (0, 584, kW, 40); };
            finish();
            host->selectModule (1);
        }

    protected:
        void tick() override
        {
            if (host != nullptr && (host->message().isNotEmpty() || hadMessage))
            {
                hadMessage = host->message().isNotEmpty();
                repaint (0, 584, kW, 40);
            }
        }

        void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override
        {
            static const char* const names[10] = { "Hit", "Pickup", "Cast", "Creature", "UI", "Door", "Explosion", "Whoosh", "Power-up", "Fail" };
            const int i = proc.getPresetIndex() - 1;
            const bool ev = i >= 0 && i < kPresetsPerEvent * evCount;
            labels.add ("EVENT"); values.add (ev ? names[i / kPresetsPerEvent] : "custom");
            labels.add ("ERA");   values.add (fmt (pEra));
            labels.add ("MODE");  values.add (fmt (pMode));
            rightLabel = "VOICES";
            const auto* v = host != nullptr ? host->viewPtr() : nullptr;
            rightValue = v != nullptr ? juce::String (v->voices) : juce::String ("0");
        }

        void paintOverChildren (juce::Graphics& g) override
        {
            if (host == nullptr || host->message().isEmpty()) return;
            const auto& msg = host->message();
            g.setFont (skc::sans (11.5f));
            const int w = juce::jmin (kW - 40, 40 + (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), msg));
            const juce::Rectangle<float> r ((float) (kW - w) * 0.5f, 592.0f, (float) w, 26.0f);
            g.setColour (skc::bg.withAlpha (0.96f)); g.fillRoundedRectangle (r, 2.0f);
            g.setColour (skc::brass); g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);
            g.setColour (skc::text);
            g.drawFittedText (msg, r.toNearestInt().reduced (8, 0), juce::Justification::centred, 1, 0.8f);
        }

    private:
        // a plate widget the host owns: placed in the plate's own coordinates
        void put (juce::Component& c, juce::Rectangle<int> r)
        {
            c.setBounds (r.translated (plateRect.getX(), plateRect.getY()));
            addAndMakeVisible (c);
        }

        void openExtras()
        {
            if (gear == nullptr) return;
            juce::CallOutBox::launchAsynchronously (std::make_unique<ExtrasPanel> (proc, [this] { proc.reroll(); }), gear->getBounds(), this);
        }

        ConjureProcessor& typed;
        ConjureMap map;
        Host* host = nullptr;
        std::unique_ptr<GearButton> gear;
        bool hadMessage = false;
    };
}

juce::AudioProcessorEditor* ConjureTraits::createEditor (sk::SkProcessorBase& p)
{
    skc::grimoireAccent() = { gc::ember, gc::emberHi, gc::bone, gc::glow };     // (other plugins' editors may have set their own)
    skc::applyStyle();
    return sk::ui::makeEditor<ConjureEditor> (static_cast<ConjureProcessor&> (p));
}
