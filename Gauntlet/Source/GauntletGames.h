#pragma once

// Gauntlet's four rituals. Each is one simple thing you do with the mouse,
// drawn in thin lines like Warband's map:
//
//   Wisp Circle   (delay)       click inside the circle to cast a wisp; every
//                               time it strikes the ring it echoes
//   Drowned Well  (filter)      cast the lantern into the dark (depth is the
//                               cutoff); when something bites, keep it in your
//                               light (hold to lift, let go to sink) until it
//                               is bound. In the fight the creature IS the
//                               filter: its height is the cutoff
//   Brazier       (saturation)  offer sigils to the fire (each is a flavour of
//                               drive) and stoke it by circling the bowl
//   Bone Casting  (stutter)     cast three bones on the altar; on the next beat
//                               they become a stutter; keep bones and cast again

#include "GauntletGameKit.h"

namespace gk
{
    //==========================================================================
    class WispCircle : public Game
    {
    public:
        explicit WispCircle (Host& h) : Game (h) {}

        juce::String title() const override { return "The Wisp Circle"; }
        juce::String status() const override { return "Echoes " + juce::String (echoes); }
        juce::String hint() const override { return casts < 3 ? "Click inside the circle to cast a wisp" : juce::String(); }

        void update (float dt) override
        {
            tickCommon (dt);
            const float speed = 200.0f + 300.0f * host.param (gnt::pRcSpeed) / 100.0f;
            for (auto& w : wisps)
            {
                if (! w.on) continue;
                const int steps = std::max (1, (int) std::ceil (speed * dt / 4.0f));
                for (int k = 0; k < steps && w.on; ++k)
                {
                    w.p += w.d * (speed * dt / (float) steps);
                    const P r = w.p - C;
                    const float dist = r.getDistanceFromOrigin();
                    if (dist > Rad - 3.0f)
                    {
                        const P n = r / dist;
                        w.d -= n * (2.0f * (w.d.x * n.x + w.d.y * n.y));
                        w.p = C + n * (Rad - 3.0f);
                        strike (w, n);
                    }
                }
                for (int k = (int) w.trail.size() - 1; k > 0; --k) w.trail[(size_t) k] = w.trail[(size_t) (k - 1)];
                w.trail[0] = w.p;
            }
            for (auto& r : runeGlow) r = approach (r, 0.0f, 3.0f, dt);
            for (auto& m : marks) m.age += dt;
            marks.erase (std::remove_if (marks.begin(), marks.end(), [] (const Mark& m) { return m.age > m.delay + 0.6f; }), marks.end());
        }

        void paint (juce::Graphics& g) override
        {
            // the circle, its inner ring and the four runes
            softGlow (g, C, Rad * 1.2f, skc::brass, 0.05f);
            g.setColour (skc::brass.withAlpha (0.8f));
            g.drawEllipse (C.x - Rad, C.y - Rad, Rad * 2.0f, Rad * 2.0f, 1.5f);
            dashedCircle (g, C, Rad - 12.0f, skc::brass.withAlpha (0.3f));
            dashedCircle (g, C, 26.0f, skc::brass.withAlpha (0.25f), 2.0f, 4.0f);
            for (int k = 0; k < 24; ++k)
            {
                const float a = (float) k * twoPi / 24.0f;
                const float r0 = Rad + 3.0f, r1 = Rad + (k % 6 == 0 ? 10.0f : 6.0f);
                g.setColour (skc::brass.withAlpha (0.45f));
                g.drawLine (C.x + std::cos (a) * r0, C.y + std::sin (a) * r0, C.x + std::cos (a) * r1, C.y + std::sin (a) * r1, 1.0f);
            }
            for (int k = 0; k < 4; ++k)
            {
                const float a = runeAngle (k);
                const P rp (C.x + std::cos (a) * (Rad + 22.0f), C.y + std::sin (a) * (Rad + 22.0f));
                softGlow (g, rp, 18.0f, skc::rust, runeGlow[(size_t) k] * 0.6f);
                sigil (g, k, rp, 14.0f, skc::brass.withAlpha (0.6f).interpolatedWith (skc::rust.brighter (0.3f), runeGlow[(size_t) k]));
            }
            // where the echoes come back
            for (const auto& m : marks)
            {
                const float a = m.age - m.delay;
                if (a < 0.0f) { g.setColour (skc::dim.withAlpha (0.35f)); g.fillRect (m.p.x - 1.0f, m.p.y - 1.0f, 2.0f, 2.0f); continue; }
                const float u = 1.0f - a / 0.6f, r = 3.0f + a * 30.0f;
                g.setColour ((m.rune ? skc::rust.brighter (0.3f) : skc::brass).withAlpha (0.6f * u));
                g.drawEllipse (m.p.x - r, m.p.y - r, r * 2.0f, r * 2.0f, 1.0f);
            }
            // the wisps
            for (const auto& w : wisps)
            {
                if (! w.on) continue;
                for (size_t k = 1; k < w.trail.size(); ++k)
                {
                    g.setColour (skc::spark.withAlpha (0.35f * w.energy * (1.0f - (float) k / (float) w.trail.size())));
                    g.drawLine (juce::Line<float> (w.trail[k - 1], w.trail[k]), 1.5f);
                }
                softGlow (g, w.p, 12.0f, skc::spark, 0.5f * w.energy);
                g.setColour (skc::spark.withAlpha (0.4f + 0.6f * w.energy));
                g.fillEllipse (w.p.x - 2.5f, w.p.y - 2.5f, 5.0f, 5.0f);
            }
            fx.paint (g);
            paintWhisper (g);
        }

        void down (P p, const juce::ModifierKeys& m) override
        {
            if (m.isPopupMenu()) { for (auto& w : wisps) w.on = false; return; }
            if (p.getDistanceFrom (C) > Rad) return;
            P d = p - C;
            if (d.getDistanceFromOrigin() < 4.0f) d = { rnd.nextFloat() - 0.5f, -1.0f };
            d /= d.getDistanceFromOrigin();
            for (auto& w : wisps)
                if (! w.on) { w.on = true; w.p = C; w.d = d; w.energy = 1.0f; w.trail.fill (C); ++casts; fx.ripple (C, skc::spark, 18.0f); return; }
        }
        void action() override { down (C + P (rnd.nextFloat() - 0.5f, -1.0f) * 20.0f, {}); }
        void rest() override { for (auto& w : wisps) w.on = false; }

    private:
        struct Wisp { bool on = false; P p, d; float energy = 1; std::array<P, 8> trail {}; };
        struct Mark { P p; float age = 0, delay = 0.3f; bool rune = false; };
        const P C { 260.0f, 160.0f };
        static constexpr float Rad = 118.0f;

        static float runeAngle (int k) { return -pi * 0.5f + (float) k * pi * 0.5f; }

        void strike (Wisp& w, P n)
        {
            // which part of the ring: the top is bright, the bottom warm, a rune an octave up
            const float a = std::atan2 (n.y, n.x);
            int surface = n.y < -0.5f ? 0 : (n.y > 0.5f ? 2 : 1);
            bool rune = false;
            for (int k = 0; k < 4; ++k)
            {
                float d = std::abs (a - runeAngle (k));
                if (d > pi) d = twoPi - d;
                if (d < 0.16f) { surface = 3; rune = true; runeGlow[(size_t) k] = 1.0f; }
            }
            host.send (gnt::evRcHit, clamp01 ((w.p.x - (C.x - Rad)) / (2.0f * Rad)), (float) surface, w.energy);
            ++echoes;
            if (marks.size() < 60) marks.push_back ({ w.p, 0.0f, host.haveView ? host.view.echoSec : 0.375f, rune });
            fx.burst (w.p, rune ? 8 : 3, rune ? skc::rust.brighter (0.3f) : skc::spark, 60.0f, 0.4f);
            w.energy *= 0.8f;
            if (w.energy < 0.12f) { w.on = false; fx.burst (w.p, 6, skc::dim, 30.0f, 0.5f); }
            if (rune && rnd.nextFloat() < 0.3f) { static const char* words[] = { "It answers.", "Again.", "Louder.", "It hears you." }; whisper (words[rnd.nextInt (4)]); }
        }

        std::array<Wisp, 12> wisps {};
        std::array<float, 4> runeGlow {};
        std::vector<Mark> marks;
        int echoes = 0, casts = 0;
    };

    //==========================================================================
    class DrownedWell : public Game
    {
    public:
        explicit DrownedWell (Host& h) : Game (h) {}

        juce::String title() const override { return "The Drowned Well"; }
        juce::String status() const override { return "Bound " + juce::String (bound) + "  -  Lost " + juce::String (lost); }
        juce::String hint() const override
        {
            switch (state)
            {
                case idle:    return "Hold to charge the cast, let go to drop the lantern (deeper is darker)";
                case casting: return "Let go!";
                case waiting: return "Wait for it... (right-click reels in)";
                case bite:    return "!  Click!";
                case fight:   return "Hold to lift the light, let go to let it sink. Keep the creature in the light";
                default:      return {};
            }
        }

        void update (float dt) override
        {
            tickCommon (dt);
            stateT += dt;
            const float strength = host.param (gnt::pFsFight) / 100.0f;
            eyesA = approach (eyesA, (state == bite || state == fight) ? 1.0f : 0.0f, 8.0f, dt);
            float sendDepth = depth, tension = 0.0f;

            switch (state)
            {
                case idle:
                    depth = approach (depth, 0.0f, 5.0f, dt);
                    break;
                case casting:
                    power = 0.5f - 0.5f * std::cos (stateT * 2.6f);   // swings up and down while you hold
                    depth = approach (depth, 0.0f, 5.0f, dt);
                    if (! mouseIsDown) release();
                    break;
                case waiting:
                    depth = approach (depth, castDepth, 4.0f, dt);
                    biteIn -= dt * (0.5f + 1.0f * depth);
                    if (biteIn <= 0.0f) { state = bite; stateT = 0.0f; eyeX = 260.0f + (rnd.nextBool() ? -1.0f : 1.0f) * rnd.nextFloat() * 30.0f; fx.ripple (lantern(), skc::rust, 30.0f); }
                    if (depth > 0.45f && rnd.nextFloat() < dt * 0.15f) { ghostEyes = 1.0f; ghostX = rnd.nextBool() ? 214.0f : 306.0f; ghostY = yFor (depth + 0.1f + rnd.nextFloat() * 0.2f); }
                    break;
                case bite:
                    depth += std::sin (stateT * 40.0f) * 0.002f;   // the line twitches
                    if (stateT > 1.0f - 0.4f * strength) { whisper ("It slipped away."); toWaiting(); }
                    break;
                case fight:
                    updateFight (dt, strength);
                    sendDepth = fishDepth();                         // the creature is the filter now
                    tension = inZone ? 0.25f + 0.55f * catchMeter : 0.95f;   // closer to binding it, the more the line sings; lost, it squeals
                    break;
                case won:
                case broke:
                    depth = approach (depth, 0.0f, 3.0f, dt);
                    if (stateT > 1.4f) { state = idle; stateT = 0.0f; }
                    break;
                default: break;
            }
            ghostEyes = approach (ghostEyes, 0.0f, 0.8f, dt);
            const bool still = state == idle || state == won || state == broke || state == casting;
            host.send (gnt::evFsLine, still ? 0.0f : clamp01 (sendDepth), tension, (float) engineState());
        }

        void paint (juce::Graphics& g) override
        {
            // the shaft: two walls, a rim, the dark below
            const float x0 = 210.0f, x1 = 310.0f;
            g.setGradientFill (juce::ColourGradient (skc::bg.withAlpha (0.0f), 0.0f, 40.0f, juce::Colours::black.withAlpha (0.65f), 0.0f, H, false));
            g.fillRect (R (x0, 40.0f, x1 - x0, H - 40.0f));
            g.setColour (skc::brass.withAlpha (0.7f));
            g.drawLine (x0, 40.0f, x0, H, 1.5f);
            g.drawLine (x1, 40.0f, x1, H, 1.5f);
            g.drawEllipse (x0 - 6.0f, 32.0f, x1 - x0 + 12.0f, 16.0f, 1.5f);
            for (int k = 0; k < 14; ++k)
            {
                const float y = 60.0f + (float) k * 18.0f;
                g.setColour (skc::brass.withAlpha (0.12f));
                g.drawLine (x0, y, x0 + 8.0f, y + 6.0f, 1.0f);
                g.drawLine (x1, y + 9.0f, x1 - 8.0f, y + 15.0f, 1.0f);
            }
            // what each depth sounds like (on the left, so the fight has room on the right)
            const int type = (int) std::lround (host.param (gnt::pFsType));
            const double range = host.param (gnt::pFsDepth) / 100.0;
            g.setFont (bodyFont (11.0f));
            for (int k = 0; k <= 4; ++k)
            {
                const float dd = (float) k / 4.0f, y = yFor (dd);
                const double hz = gnt::fishCutoff (type, range, dd);
                g.setColour (skc::dim.withAlpha (0.6f));
                g.drawLine (x0 - 14.0f, y, x0 - 6.0f, y, 1.0f);
                g.drawText (hz >= 1000.0 ? juce::String (hz / 1000.0, hz >= 10000.0 ? 0 : 1) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz",
                            R (x0 - 90.0f, y - 7.0f, 72.0f, 14.0f), juce::Justification::centredRight, false);
            }
            if (ghostEyes > 0.02f) eyes (g, { ghostX, ghostY }, 0.5f * ghostEyes);

            // the line and the lantern (in the fight it follows the creature)
            const P l = lantern();
            g.setColour (skc::text.withAlpha (0.5f).interpolatedWith (skc::rust, state == fight && ! inZone ? 0.8f : 0.0f));
            g.drawLine (260.0f, 24.0f, l.x, l.y - 6.0f, state == fight ? 1.5f : 1.0f);
            softGlow (g, l, 40.0f, juce::Colour (0xffffc46b), 0.25f);
            g.setColour (skc::brass);
            g.drawRect (R (l.x - 4.0f, l.y - 6.0f, 8.0f, 11.0f), 1.2f);
            g.setColour (juce::Colour (0xffffd08a));
            g.fillRect (R (l.x - 2.0f, l.y - 4.0f, 4.0f, 7.0f));
            if (eyesA > 0.02f && state != fight) eyes (g, { eyeX, l.y + 22.0f }, eyesA);
            if (state == bite)
            {
                g.setColour (skc::rust.brighter (0.4f));
                g.setFont (titleFont (30.0f));
                g.drawText ("!", R (l.x - 20.0f, l.y - 60.0f, 40.0f, 40.0f), juce::Justification::centred, false);
            }

            // casting: the power bar
            if (state == casting)
            {
                const R bar (330.0f, 70.0f, 14.0f, 200.0f);
                g.setColour (skc::panel); g.fillRect (bar);
                g.setColour (skc::brass.withAlpha (0.7f)); g.drawRect (bar, 1.0f);
                const float h = bar.getHeight() * power;
                g.setColour (skc::rust.interpolatedWith (skc::spark, power));
                g.fillRect (R (bar.getX() + 2.0f, bar.getBottom() - h, bar.getWidth() - 4.0f, h));
                g.setColour (skc::dim); g.setFont (bodyFont (11.0f));
                g.drawText ("deeper", R (bar.getRight() + 6.0f, bar.getY(), 60.0f, 14.0f), juce::Justification::centredLeft, false);
            }

            // the fight: the creature in its column, your light, the binding
            if (state == fight)
            {
                const R col = column();
                g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRect (col);
                g.setColour (skc::brass.withAlpha (0.8f)); g.drawRect (col, 1.5f);
                const float zy = col.getY() + zoneTop * col.getHeight(), zh = zoneSize * col.getHeight();
                g.setColour ((inZone ? juce::Colour (0xffffd08a) : skc::brass).withAlpha (inZone ? 0.35f : 0.18f));
                g.fillRect (R (col.getX() + 2.0f, zy, col.getWidth() - 4.0f, zh));
                g.setColour (juce::Colour (0xffffd08a).withAlpha (0.8f));
                g.drawRect (R (col.getX() + 2.0f, zy, col.getWidth() - 4.0f, zh), 1.0f);
                const P fp (col.getCentreX() + 2.0f * std::sin (t * 9.0f), col.getY() + fishY * col.getHeight());
                softGlow (g, fp, 16.0f, skc::rust, 0.5f);
                eyes (g, fp, 1.0f);
                // the binding meter
                const R m (col.getRight() + 8.0f, col.getY(), 8.0f, col.getHeight());
                g.setColour (skc::panel); g.fillRect (m);
                g.setColour (skc::brass.withAlpha (0.6f)); g.drawRect (m, 1.0f);
                const float mh = m.getHeight() * catchMeter;
                g.setColour (catchMeter > 0.66f ? juce::Colour (0xff8fd06a) : (catchMeter > 0.33f ? skc::brass : skc::rust));
                g.fillRect (R (m.getX() + 1.5f, m.getBottom() - mh, m.getWidth() - 3.0f, mh));
                g.setColour (skc::dim); g.setFont (bodyFont (11.0f));
                g.drawText (fishName, R (col.getX() - 20.0f, col.getBottom() + 4.0f, 120.0f, 14.0f), juce::Justification::centredLeft, false);
            }
            fx.paint (g);
            paintWhisper (g);
        }

        void down (P, const juce::ModifierKeys& m) override
        {
            if (m.isPopupMenu()) { if (state == waiting || state == bite || state == casting) { state = idle; stateT = 0.0f; } return; }
            if (state == bite) { hook(); return; }
            if (state == idle) { state = casting; stateT = 0.0f; power = 0.0f; }
        }
        void action() override { if (state == bite) hook(); else if (state == idle) { power = 0.25f + 0.6f * rnd.nextFloat(); release(); } }   // space: a quick cast
        void rest() override { state = idle; stateT = 0.0f; host.send (gnt::evFsLine, 0.0f, 0.0f, 0.0f); }
        juce::MouseCursor cursorAt (P) const override { return juce::MouseCursor::PointingHandCursor; }

    private:
        enum State { idle = 0, casting, waiting, bite, fight, won, broke };

        float yFor (float d) const { return 60.0f + juce::jlimit (0.0f, 1.2f, d) * 230.0f; }
        R column() const { return { 350.0f, 50.0f, 34.0f, 240.0f }; }
        // in the fight the creature's height in its column is the depth (top = surface = open)
        float fishDepth() const { return juce::jlimit (0.0f, 1.0f, fishY); }
        P lantern() const { return { 260.0f + 2.0f * std::sin (t * 0.9f), yFor (state == fight ? fishDepth() : depth) }; }

        int engineState() const
        {
            switch (state) { case waiting: return gnt::fsWaiting; case bite: return gnt::fsBite; case fight: return gnt::fsFight;
                             case won: return gnt::fsLanded; case broke: return gnt::fsSnapped; default: return gnt::fsIdle; }
        }

        void release()
        {
            castDepth = 0.06f + 0.94f * power;
            state = waiting; stateT = 0.0f;
            biteIn = 1.5f + rnd.nextFloat() * 3.5f;
            fx.ripple ({ 260.0f, yFor (castDepth) }, skc::spark, 26.0f);
        }

        void toWaiting() { state = waiting; stateT = 0.0f; biteIn = 2.0f + rnd.nextFloat() * 4.0f; }

        static void eyes (juce::Graphics& g, P c, float a)
        {
            for (int s = -1; s <= 1; s += 2)
            {
                const P e (c.x + (float) s * 7.0f, c.y);
                softGlow (g, e, 10.0f, skc::rust, 0.5f * a);
                g.setColour (skc::rust.brighter (0.3f).withAlpha (a));
                g.fillEllipse (e.x - 3.0f, e.y - 1.2f, 6.0f, 2.4f);
            }
        }

        void hook()
        {
            state = fight; stateT = 0.0f;
            const float strength = host.param (gnt::pFsFight) / 100.0f;
            // deeper waters hold bigger, wilder things
            difficulty = juce::jlimit (0.05f, 1.0f, 0.25f * strength + 0.55f * strength * depth + 0.35f * depth);
            static const char* names[] = { "a pale eel", "a lantern carp", "a bone pike", "a drowned maw", "the well's own heart" };
            fishName = names[juce::jlimit (0, 4, (int) (difficulty * 4.99f))];
            fishY = juce::jlimit (0.1f, 0.9f, depth); fishTarget = fishY; fishV = 0.0f;
            zoneSize = 0.36f - 0.16f * difficulty;
            zoneTop = juce::jlimit (0.0f, 1.0f - zoneSize, fishY - zoneSize * 0.5f); zoneV = 0.0f;
            catchMeter = 0.3f;
            lastTug = host.haveView ? host.view.tugCount : 0;
            whisper ("Something heavy: " + fishName + ".");
        }

        void updateFight (float dt, float)
        {
            // the creature: it picks somewhere to go, and darts on the beat (the engine's tugs)
            const bool tugged = host.haveView && host.view.tugCount != lastTug;
            if (host.haveView) lastTug = host.view.tugCount;
            nextMove -= dt;
            if (tugged || nextMove <= 0.0f)
            {
                const float reach = 0.15f + 0.6f * difficulty;
                fishTarget = juce::jlimit (0.03f, 0.97f, fishY + (rnd.nextFloat() * 2.0f - 1.0f) * reach);
                if (tugged) { fishV += (fishTarget - fishY) * (4.0f + 10.0f * difficulty); fx.ripple (lantern(), skc::rust, 16.0f, 0.3f); }
                nextMove = 0.3f + rnd.nextFloat() * (1.6f - difficulty);
            }
            const float pull = 6.0f + 18.0f * difficulty;
            fishV += (fishTarget - fishY) * pull * dt;
            fishV *= std::exp (-dt * (5.0f - 2.0f * difficulty));
            fishY = juce::jlimit (0.0f, 1.0f, fishY + fishV * dt);

            // your light: lifts while you hold, sinks when you let go, bounces off the bottom
            zoneV += (mouseIsDown ? -2.6f : 2.2f) * dt;
            zoneV *= std::exp (-dt * 1.2f);
            zoneTop += zoneV * dt;
            if (zoneTop < 0.0f) { zoneTop = 0.0f; zoneV = 0.0f; }
            if (zoneTop > 1.0f - zoneSize) { zoneTop = 1.0f - zoneSize; zoneV = -std::abs (zoneV) * 0.35f; }

            inZone = fishY >= zoneTop && fishY <= zoneTop + zoneSize;
            catchMeter += (inZone ? 0.32f - 0.1f * difficulty : -(0.2f + 0.12f * difficulty)) * dt;
            if (catchMeter >= 1.0f)
            {
                ++bound;
                host.send (gnt::evFsLanded, 0.5f + 0.5f * difficulty);
                whisper ("Bound: " + fishName + ".");
                fx.burst ({ 260.0f, 50.0f }, 20, skc::rust.brighter (0.3f), 90.0f, 0.9f);
                state = won; stateT = 0.0f; depth = fishDepth();
            }
            else if (catchMeter <= 0.0f)
            {
                ++lost;
                whisper ("It went back into the dark.");
                state = broke; stateT = 0.0f; depth = fishDepth();
            }
        }

        State state = idle;
        float stateT = 0, depth = 0, castDepth = 0.5f, power = 0, biteIn = 3, eyesA = 0, eyeX = 260;
        float fishY = 0.5f, fishTarget = 0.5f, fishV = 0, nextMove = 0, zoneTop = 0.3f, zoneSize = 0.3f, zoneV = 0, catchMeter = 0.3f, difficulty = 0.5f;
        bool inZone = false;
        juce::String fishName;
        float ghostEyes = 0, ghostX = 214, ghostY = 200;
        int lastTug = 0, bound = 0, lost = 0;
    };

    //==========================================================================
    class Brazier : public Game
    {
    public:
        explicit Brazier (Host& h) : Game (h) {}

        juce::String title() const override { return "The Brazier"; }
        float whisperY() const override { return 6.0f; }
        juce::String status() const override
        {
            static const char* band[4] = { "Cold", "Warm", "Hot", "It hungers" };
            return band[heatBand()];
        }
        juce::String hint() const override
        {
            if (offerings < 2) return "Click a sigil to offer it to the fire";
            if (stokes < 1) return "Hold and circle the bowl to stoke it. Right-click it to smother the fire";
            return {};
        }

        void update (float dt) override
        {
            tickCommon (dt);
            for (auto& s : glowS) s = approach (s, 0.0f, 3.0f, dt);
            if (stoking)
            {
                stirVel = approach (stirVel, 0.0f, 3.0f, dt);
                host.send (gnt::evCdStir, clamp01 (stirVel / 650.0f));
            }
            for (auto& f : flying) f.u += dt / 0.4f;
            for (auto& f : flying)
                if (f.u >= 1.0f && ! f.done) { f.done = true; host.send (gnt::evCdAdd, (float) f.i, 0.35f); fx.burst ({ C.x, C.y - 10.0f }, 10, colour (f.i), 70.0f); }
            flying.erase (std::remove_if (flying.begin(), flying.end(), [] (const Fly& f) { return f.done; }), flying.end());
            const int band = heatBand();
            if (band == 3 && lastBand != 3) { static const char* w[] = { "It hungers.", "More.", "Feed it.", "It is never enough." }; whisper (w[rnd.nextInt (4)]); }
            lastBand = band;
        }

        void paint (juce::Graphics& g) override
        {
            const float heat = host.haveView ? host.view.heat : 0.0f;
            // the pentagram the sigils sit on
            P pts[5];
            for (int i = 0; i < 5; ++i) pts[i] = sigilPos (i);
            g.setColour (skc::brass.withAlpha (0.15f));
            for (int i = 0; i < 5; ++i) g.drawLine (juce::Line<float> (pts[i], pts[(i + 2) % 5]), 1.0f);
            dashedCircle (g, C, SR, skc::brass.withAlpha (0.25f));
            // the heat, as an arc round the bowl
            {
                juce::Path bg, fg;
                const float a0 = -pi * 0.8f, a1 = pi * 0.8f;
                bg.addCentredArc (C.x, C.y, 74.0f, 74.0f, 0.0f, a0, a1, true);
                fg.addCentredArc (C.x, C.y, 74.0f, 74.0f, 0.0f, a0, a0 + (a1 - a0) * clamp01 (heat), true);
                g.setColour (skc::border);
                g.strokePath (bg, juce::PathStrokeType (3.0f));
                g.setColour (heatBand() == 3 ? skc::rust.brighter (0.2f) : skc::brass);
                g.strokePath (fg, juce::PathStrokeType (3.0f));
            }
            // the bowl and its legs
            const juce::Colour fire = flameColour();
            softGlow (g, { C.x, C.y - 10.0f }, 70.0f + 40.0f * heat, fire, 0.1f + 0.3f * heat);
            juce::Path bowl;
            bowl.addCentredArc (C.x, C.y, 44.0f, 30.0f, 0.0f, pi * 0.5f, pi * 1.5f, true);
            g.setColour (skc::brass.withAlpha (0.85f));
            g.strokePath (bowl, juce::PathStrokeType (1.6f));
            g.drawLine (C.x - 44.0f, C.y, C.x + 44.0f, C.y, 1.6f);
            g.drawLine (C.x - 22.0f, C.y + 26.0f, C.x - 30.0f, C.y + 48.0f, 1.2f);
            g.drawLine (C.x + 22.0f, C.y + 26.0f, C.x + 30.0f, C.y + 48.0f, 1.2f);
            g.drawLine (C.x, C.y + 30.0f, C.x, C.y + 50.0f, 1.2f);
            // the flames: thin tongues, taller with heat
            float sum = 0.0f;
            if (host.haveView) for (auto v : host.view.pot) sum += v;
            const int n = 5 + juce::roundToInt (heat * 6.0f);
            for (int k = 0; k < n; ++k)
            {
                const float x = C.x - 34.0f + 68.0f * ((float) k + 0.5f) / (float) n;
                const float hgt = (8.0f + 50.0f * heat + 14.0f * std::min (1.0f, sum)) * (0.6f + 0.4f * std::sin (t * (7.0f + (float) k) + (float) k * 1.7f));
                juce::Path f;
                f.startNewSubPath (x, C.y - 1.0f);
                f.quadraticTo (x + 6.0f * std::sin (t * 3.0f + (float) k), C.y - hgt * 0.6f, x + 3.0f * std::sin (t * 5.0f + (float) k), C.y - hgt);
                g.setColour (fire.withAlpha (0.8f));
                g.strokePath (f, juce::PathStrokeType (1.3f));
            }
            // the sigils
            static const char* names[5] = { "Ember", "Bone", "Frost", "Venom", "Moss" };
            for (int i = 0; i < 5; ++i)
            {
                const P p = sigilPos (i);
                const float amt = host.haveView ? clamp01 (host.view.pot[(size_t) i] / 1.2f) : 0.0f;
                const bool hover = p.getDistanceFrom (mouse) < 22.0f;
                softGlow (g, p, 30.0f, colour (i), 0.15f * amt + 0.5f * glowS[(size_t) i]);
                g.setColour (skc::panel);
                g.fillEllipse (p.x - 19.0f, p.y - 19.0f, 38.0f, 38.0f);
                g.setColour (hover ? skc::text : skc::brass.withAlpha (0.7f));
                g.drawEllipse (p.x - 19.0f, p.y - 19.0f, 38.0f, 38.0f, 1.2f);
                if (amt > 0.01f)
                {
                    juce::Path arc;
                    arc.addCentredArc (p.x, p.y, 23.0f, 23.0f, 0.0f, 0.0f, twoPi * amt, true);
                    g.setColour (colour (i));
                    g.strokePath (arc, juce::PathStrokeType (2.0f));
                }
                sigil (g, i, p, 20.0f, colour (i).interpolatedWith (skc::text, 0.3f));
                g.setColour (skc::dim);
                g.setFont (titleFont (12.0f));
                g.drawText (names[i], R (p.x - 40.0f, p.y + 22.0f, 80.0f, 14.0f), juce::Justification::centred, false);
            }
            for (const auto& f : flying)
            {
                const P a = sigilPos (f.i), b (C.x, C.y - 10.0f);
                const float u = easeOut (f.u);
                const P p (a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u);
                softGlow (g, p, 10.0f, colour (f.i), 0.7f);
                g.setColour (colour (f.i));
                g.fillRect (p.x - 2.0f, p.y - 2.0f, 4.0f, 4.0f);
            }
            fx.paint (g);
            paintWhisper (g);
        }

        void down (P p, const juce::ModifierKeys& m) override
        {
            if (m.isPopupMenu())
            {
                if (p.getDistanceFrom (C) < 60.0f) { host.send (gnt::evCdEmpty); fx.burst (C, 20, skc::dim, 80.0f); whisper ("Smothered."); }
                return;
            }
            for (int i = 0; i < 5; ++i)
                if (sigilPos (i).getDistanceFrom (p) < 22.0f)
                {
                    flying.push_back ({ i, 0.0f, false });
                    glowS[(size_t) i] = 1.0f;
                    ++offerings;
                    return;
                }
            if (p.getDistanceFrom (C) < 90.0f) { stoking = true; lastP = p; lastT = t; ++stokes; }
        }
        void drag (P p) override
        {
            if (! stoking) return;
            const float dt = std::max (1.0f / 240.0f, t - lastT);
            stirVel = approach (stirVel, p.getDistanceFrom (lastP) / dt, 10.0f, dt);
            lastP = p; lastT = t;
        }
        void up (P) override { stoking = false; }
        void rest() override { stoking = false; }

    private:
        struct Fly { int i; float u; bool done; };
        const P C { 260.0f, 168.0f };
        static constexpr float SR = 122.0f;

        P sigilPos (int i) const { const float a = -pi * 0.5f + (float) i * twoPi / 5.0f; return { C.x + std::cos (a) * SR, C.y + std::sin (a) * SR * 0.92f }; }

        static juce::Colour colour (int i)
        {
            static const juce::uint32 c[5] = { 0xffd9622e, 0xffc9b48a, 0xff8fb8c9, 0xff8fa64a, 0xff5f7a46 };
            return juce::Colour (c[juce::jlimit (0, 4, i)]);
        }

        juce::Colour flameColour() const
        {
            float sum = 0.0f, r = 0.0f, gg = 0.0f, b = 0.0f;
            if (host.haveView)
                for (int i = 0; i < 5; ++i)
                {
                    const float w = host.view.pot[(size_t) i];
                    const auto c = colour (i);
                    r += c.getFloatRed() * w; gg += c.getFloatGreen() * w; b += c.getFloatBlue() * w; sum += w;
                }
            const juce::Colour base (0xffd98a3e);
            if (sum < 0.02f) return base;
            return base.interpolatedWith (juce::Colour::fromFloatRGBA (r / sum, gg / sum, b / sum, 1.0f), std::min (1.0f, sum));
        }

        int heatBand() const
        {
            const float h = host.haveView ? host.view.heat : 0.0f;
            return h < 0.22f ? 0 : (h < 0.5f ? 1 : (h < 0.78f ? 2 : 3));
        }

        std::array<float, 5> glowS {};
        std::vector<Fly> flying;
        bool stoking = false;
        float stirVel = 0, lastT = 0;
        P lastP;
        int offerings = 0, stokes = 0, lastBand = 0;
    };

    //==========================================================================
    class BoneCasting : public Game
    {
    public:
        explicit BoneCasting (Host& h) : Game (h)
        {
            for (int i = 0; i < 3; ++i) { bones[(size_t) i].p = bones[(size_t) i].to = { C.x - 40.0f + 40.0f * (float) i, C.y + 20.0f }; bones[(size_t) i].face = 1 + i * 2; }
        }

        juce::String title() const override { return "Bone Casting"; }
        juce::String status() const override { return "Casts " + juce::String (casts); }
        juce::String hint() const override
        {
            if (anyFlying()) return {};
            if (std::all_of (bones.begin(), bones.end(), [] (const Bone& b) { return b.kept; })) return "Release a bone to cast again";
            return casts == 0 ? "Click the altar to cast the bones" : (casts < 4 ? "Click a bone to keep it, then cast the rest again" : juce::String());
        }

        void update (float dt) override
        {
            tickCommon (dt);
            for (auto& b : bones)
            {
                if (b.u >= 1.0f) continue;
                if (b.delay > 0.0f) { b.delay -= dt; continue; }
                b.u = std::min (1.0f, b.u + dt / 0.6f);
                const float e = easeOut (b.u);
                b.p = { b.from.x + (b.to.x - b.from.x) * e, b.from.y + (b.to.y - b.from.y) * e - std::sin (b.u * pi) * 40.0f };
                b.ang = b.spin * (1.0f - e);
                if (b.u < 0.8f && rnd.nextFloat() < dt * 18.0f) b.face = 1 + rnd.nextInt (6);
                if (b.u >= 1.0f) { b.face = b.finalFace; fx.burst (b.p, 4, skc::dim, 30.0f, 0.4f); }
            }
            if (pending && ! anyFlying())
            {
                pending = false;
                host.send (gnt::evDcRoll, (float) bones[0].face, (float) bones[1].face, (float) bones[2].face);
                plan = gnt::DicePlan::from (bones[0].face, bones[1].face, bones[2].face);
                haveResult = true;
                if (plan.combo == gnt::DicePlan::triple) whisper ("The bones agree.");
                else if (plan.combo == gnt::DicePlan::straight) whisper ("A path opens.");
                else if (plan.combo == gnt::DicePlan::pair) whisper ("Twice.");
            }
        }

        void paint (juce::Graphics& g) override
        {
            // the altar
            g.setColour (skc::brass.withAlpha (0.75f));
            g.drawEllipse (C.x - Rad, C.y - Rad * 0.62f, Rad * 2.0f, Rad * 1.24f, 1.5f);
            g.setColour (skc::brass.withAlpha (0.25f));
            g.drawEllipse (C.x - Rad + 12.0f, C.y - Rad * 0.62f + 8.0f, Rad * 2.0f - 24.0f, Rad * 1.24f - 16.0f, 1.0f);
            for (int k = 0; k < 12; ++k)
            {
                const float a = (float) k * twoPi / 12.0f;
                const P p (C.x + std::cos (a) * (Rad + 10.0f), C.y + std::sin (a) * (Rad * 0.62f + 8.0f));
                g.setColour (skc::brass.withAlpha (0.35f));
                g.fillRect (p.x - 1.0f, p.y - 1.0f, 2.0f, 2.0f);
            }
            // the beat: four marks above the altar, and where the cast will land
            if (host.haveView)
            {
                const auto& v = host.view;
                const int cur = ((int) std::floor (v.beat) % 4 + 4) % 4;
                const float frac = v.beat - std::floor (v.beat);
                const int target = v.armed ? ((int) std::floor (v.beat + v.untilStart + 0.001f) % 4 + 4) % 4 : -1;
                for (int k = 0; k < 4; ++k)
                {
                    const P p (C.x - 45.0f + 30.0f * (float) k, 22.0f);
                    juce::Path d;
                    d.addQuadrilateral (p.x, p.y - 6.0f, p.x + 6.0f, p.y, p.x, p.y + 6.0f, p.x - 6.0f, p.y);
                    const bool lit = k == cur;
                    g.setColour (k == target ? skc::rust.brighter (0.3f) : skc::brass.withAlpha (lit ? 0.4f + 0.6f * (1.0f - frac) : 0.25f));
                    if (lit || k == target) g.fillPath (d); else g.strokePath (d, juce::PathStrokeType (1.0f));
                }
            }
            for (int i = 0; i < 3; ++i) paintBone (g, i);
            // the reading
            if (haveResult && ! anyFlying())
            {
                const bool active = host.haveView && host.view.active;
                auto beats = [] (double x)
                {
                    if (std::abs (x - 1.0 / 3.0) < 0.01) return juce::String ("1/3 beat");
                    if (std::abs (x - 1.0 / 6.0) < 0.01) return juce::String ("1/6 beat");
                    if (x < 1.0) return "1/" + juce::String (juce::roundToInt (1.0 / x)) + " beat";
                    return juce::String (x, x == std::floor (x) ? 0 : 1) + (x == 1.0 ? " beat" : " beats");
                };
                juce::String txt = gnt::DicePlan::kindName (plan.kind);
                if (plan.kind == gnt::DicePlan::tapeStop || plan.kind == gnt::DicePlan::ratchet) txt << "  -  " << beats (plan.holdBeats);
                else txt << "  -  " << beats (plan.sliceBeats) << "  -  hold " << beats (plan.holdBeats);
                g.setColour (active ? skc::rust.brighter (0.3f) : skc::text);
                g.setFont (titleFont (16.0f));
                g.drawText (txt, R (0.0f, H - 58.0f, W, 20.0f), juce::Justification::centred, false);
                if (active)
                {
                    g.setColour (skc::rust);
                    g.fillRect (R (W * 0.5f - 80.0f, H - 36.0f, 160.0f * host.view.progress, 2.0f));
                }
            }
            fx.paint (g);
            paintWhisper (g);
        }

        void down (P p, const juce::ModifierKeys& m) override
        {
            if (m.isPopupMenu()) { host.send (gnt::evDcCancel); haveResult = false; whisper ("The bones go quiet."); return; }   // stop it (Keep Playing)
            if (anyFlying()) return;
            for (auto& b : bones)
                if (b.p.getDistanceFrom (p) < 16.0f) { b.kept = ! b.kept; fx.ripple (b.p, b.kept ? skc::brass : skc::dim, 20.0f, 0.5f); return; }
            if (inAltar (p)) cast();
        }
        void action() override { cast(); }
        juce::MouseCursor cursorAt (P p) const override { return inAltar (p) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor; }

    private:
        struct Bone { P p, from, to; float u = 1, delay = 0, ang = 0, spin = 0; int face = 1, finalFace = 1; bool kept = false; };
        const P C { 260.0f, 160.0f };
        static constexpr float Rad = 150.0f;

        bool inAltar (P p) const { const float dx = (p.x - C.x) / Rad, dy = (p.y - C.y) / (Rad * 0.62f); return dx * dx + dy * dy < 1.0f; }
        bool anyFlying() const { return std::any_of (bones.begin(), bones.end(), [] (const Bone& b) { return b.u < 1.0f; }); }

        void cast()
        {
            if (anyFlying()) return;
            int k = 0;
            for (auto& b : bones)
            {
                if (b.kept) continue;
                b.from = { C.x + (rnd.nextFloat() - 0.5f) * 40.0f, H + 20.0f };
                for (int tries = 0; tries < 20; ++tries)
                {
                    const float a = rnd.nextFloat() * twoPi, r = std::sqrt (rnd.nextFloat()) * 0.75f;
                    b.to = { C.x + std::cos (a) * Rad * r, C.y + std::sin (a) * Rad * 0.62f * r };
                    bool clash = false;
                    for (const auto& o : bones) if (&o != &b && (o.kept || &o < &b) && o.to.getDistanceFrom (b.to) < 40.0f) clash = true;
                    if (! clash) break;
                }
                b.u = 0.0f; b.delay = 0.08f * (float) k;
                b.spin = (rnd.nextFloat() - 0.5f) * 12.0f;
                b.finalFace = 1 + rnd.nextInt (6);
                ++k;
            }
            if (k == 0) { whisper ("Release one."); return; }
            ++casts;
            pending = true;
            haveResult = false;
            host.send (gnt::evDcCancel);
        }

        void paintBone (juce::Graphics& g, int i) const
        {
            const auto& b = bones[(size_t) i];
            const float s = 24.0f;
            const auto tr = juce::AffineTransform::rotation (b.ang).translated (b.p);
            juce::Path body;
            body.addRoundedRectangle (-s * 0.5f, -s * 0.5f, s, s, 3.0f);
            g.setColour (skc::panel);
            g.fillPath (body, tr);
            g.setColour (b.kept ? skc::rust.brighter (0.3f) : skc::text.withAlpha (0.85f));
            g.strokePath (body, juce::PathStrokeType (b.kept ? 1.6f : 1.1f), tr);
            static const float pip[7][6][2] = {
                {}, { { 0, 0 } }, { { -1, -1 }, { 1, 1 } }, { { -1, -1 }, { 0, 0 }, { 1, 1 } },
                { { -1, -1 }, { 1, -1 }, { -1, 1 }, { 1, 1 } }, { { -1, -1 }, { 1, -1 }, { 0, 0 }, { -1, 1 }, { 1, 1 } },
                { { -1, -1 }, { 1, -1 }, { -1, 0 }, { 1, 0 }, { -1, 1 }, { 1, 1 } } };
            const int f = juce::jlimit (1, 6, b.face);
            g.setColour (skc::text);
            for (int k = 0; k < f; ++k)
            {
                P q (pip[f][k][0] * s * 0.25f, pip[f][k][1] * s * 0.25f);
                q.applyTransform (tr);
                g.fillRect (q.x - 1.5f, q.y - 1.5f, 3.0f, 3.0f);
            }
            if (b.u >= 1.0f)
            {
                static const char* role[3] = { "slice", "effect", "hold" };
                g.setColour (b.kept ? skc::rust.brighter (0.2f) : skc::dim);
                g.setFont (italicFont (12.0f));
                g.drawText (b.kept ? juce::String ("kept") : juce::String (role[i]), R (b.p.x - 30.0f, b.p.y + 14.0f, 60.0f, 14.0f), juce::Justification::centred, false);
            }
        }

        std::array<Bone, 3> bones {};
        gnt::DicePlan plan;
        int casts = 0;
        bool pending = false, haveResult = false;
    };

    //==========================================================================
    // ??? : the Hungering Rune (a secret). Feed it faster and faster. Every
    // offering bites the sound; fall behind and it eats it.
    class HungeringRune : public Game
    {
    public:
        explicit HungeringRune (Host& h) : Game (h) {}

        juce::String title() const override { return "The Hungering Rune"; }
        juce::String status() const override { return best > 0 ? "Deepest " + juce::String (best) : juce::String(); }

        void update (float dt) override
        {
            tickCommon (dt);
            pulse *= std::exp (-dt * 9.0f);
            shake *= std::exp (-dt * 9.0f);
            for (auto& r : rings) { r.r += dt * 120.0f; r.a -= dt * 1.6f; }
            rings.erase (std::remove_if (rings.begin(), rings.end(), [] (const Ring& r) { return r.a <= 0.0f; }), rings.end());
            spin += dt * (0.15f + 0.08f * demand) * (state == awake ? 1.0f : 0.2f);

            if (state == awake)
            {
                at += dt;
                const float k = 0.5f + host.param (gnt::pRnDemand) / 100.0f;
                demand = std::min (16.0f, 1.5f + at * 0.11f * k + std::pow (at / 30.0f, 2.0f) * k);
                const float rr = rate();
                const float grace = at < 2.5f ? 0.0f : 1.0f;
                if (rr < demand) dread += (demand - rr) * dt * 9.0f * grace;
                else dread -= dt * (rr - demand + 1.0f) * 7.0f;
                dread = std::max (0.0f, dread);
                if (t - lastHit > 0.6f && combo > 0) combo = 0;
                if (at > nextWhisper)
                {
                    static const char* w[] = { "Faster.", "It is not enough.", "MORE.", "Do not stop.", "Feed it.", "It sees you.", "FASTER.", "You cannot rest." };
                    whisper (w[rnd.nextInt (8)]);
                    nextWhisper = at + 4.0f + rnd.nextFloat() * 4.0f;
                }
                if (dread >= 100.0f) devour();
            }
            else if (state == dormant)
            {
                dormantT -= dt;
                dread = 100.0f * clamp01 (dormantT / 3.0f);
                if (dormantT <= 0.0f) state = asleep;
            }
            host.send (gnt::evRnState, clamp01 (dread / 100.0f), (float) tier(), state == awake ? 1.0f : 0.0f);
        }

        void paint (juce::Graphics& g) override
        {
            const float heat = state == awake ? std::min (1.0f, demand / 14.0f) : 0.0f;
            const float live = state == awake ? 1.0f : (state == dormant ? 0.3f + 0.7f * clamp01 (dormantT / 3.0f) : 0.25f);
            const juce::Colour col = skc::brass.interpolatedWith (skc::rust.brighter (0.2f), heat).withMultipliedAlpha (live);
            const P sh ((rnd.nextFloat() - 0.5f) * shake, (rnd.nextFloat() - 0.5f) * shake);
            const P c = C + sh;
            const float rad = Rad * (1.0f + 0.06f * pulse);

            softGlow (g, c, rad * 2.4f, col, (0.12f + 0.3f * pulse + 0.2f * heat) * live);
            dashedCircle (g, c, Rad * 1.25f, col.withMultipliedAlpha (0.35f), 3.0f, 6.0f);
            g.setColour (col);
            g.drawEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, 1.6f);
            g.setColour (col.withMultipliedAlpha (0.5f));
            g.drawEllipse (c.x - rad * 0.82f, c.y - rad * 0.82f, rad * 1.64f, rad * 1.64f, 1.0f);
            // the rune: a seven-pointed star, turning
            juce::Path star;
            for (int k = 0; k <= 7; ++k)
            {
                const float a = spin + (float) (k * 3 % 7) * twoPi / 7.0f - pi * 0.5f;
                const P q (c.x + std::cos (a) * rad * 0.78f, c.y + std::sin (a) * rad * 0.78f);
                if (k == 0) star.startNewSubPath (q); else star.lineTo (q);
            }
            g.setColour (col.withMultipliedAlpha (0.85f));
            g.strokePath (star, juce::PathStrokeType (1.3f));
            // its eye
            const float er = rad * (0.16f + 0.06f * pulse);
            g.setColour (skc::bg);
            g.fillEllipse (c.x - er * 1.6f, c.y - er, er * 3.2f, er * 2.0f);
            g.setColour (col);
            g.drawEllipse (c.x - er * 1.6f, c.y - er, er * 3.2f, er * 2.0f, 1.2f);
            const float open = state == awake ? 1.0f : (state == dormant ? 0.15f : 0.05f);
            g.fillEllipse (c.x - er * 0.25f, c.y - er * 0.85f * open, er * 0.5f, er * 1.7f * open);
            for (const auto& r : rings)
            {
                g.setColour (col.withMultipliedAlpha (r.a * 0.8f));
                g.drawEllipse (c.x - r.r, c.y - r.r, r.r * 2.0f, r.r * 2.0f, 1.0f);
            }
            fx.paint (g);

            // the HUD, carved into the corners
            g.setColour (skc::dim);
            g.setFont (bodyFont (10.5f));
            g.drawText ("OFFERING", R (16.0f, 10.0f, 150.0f, 12.0f), juce::Justification::centredLeft, false);
            g.drawText ("MULTIPLIER", R (W - 166.0f, 10.0f, 150.0f, 12.0f), juce::Justification::centredRight, false);
            g.setColour (skc::text);
            g.setFont (titleFont (28.0f));
            g.drawText (juce::String (score), R (16.0f, 22.0f, 200.0f, 32.0f), juce::Justification::centredLeft, false);
            g.setColour (col.withAlpha (1.0f));
            g.drawText (juce::String::charToString (0xd7) + juce::String (mult()), R (W - 216.0f, 22.0f, 200.0f, 32.0f), juce::Justification::centredRight, false);
            if (combo > 1)
            {
                g.setColour (skc::text.withAlpha (0.8f));
                g.setFont (italicFont (15.0f));
                g.drawText (juce::String (combo) + " chained", R (16.0f, 54.0f, 200.0f, 18.0f), juce::Justification::centredLeft, false);
            }
            const R bar (W * 0.5f - 150.0f, H - 34.0f, 300.0f, 6.0f);
            g.setColour (skc::dim);
            g.setFont (bodyFont (10.5f));
            g.drawText ("ITS HUNGER", bar.translated (0.0f, -16.0f).withHeight (12.0f), juce::Justification::centred, false);
            g.setColour (skc::bg);
            g.fillRect (bar);
            g.setColour (skc::border);
            g.drawRect (bar, 1.0f);
            g.setColour (skc::rust);
            g.fillRect (bar.reduced (1.0f).withWidth ((bar.getWidth() - 2.0f) * clamp01 (dread / 100.0f)));
            if (state == awake)
            {
                g.setColour (skc::dim);
                g.drawText ("YOU " + juce::String (rate(), 1) + " / s     IT DEMANDS " + juce::String (demand, 1) + " / s",
                            bar.translated (0.0f, 10.0f).withHeight (12.0f).expanded (60.0f, 0.0f), juce::Justification::centred, false);
            }
            else
            {
                // the veil
                g.setColour (skc::bg.withAlpha (0.55f));
                g.fillRect (R (0.0f, 0.0f, W, H - 54.0f));
                g.setColour (skc::text);
                g.setFont (titleFont (30.0f));
                g.drawText (state == dormant ? juce::String ("It goes dormant") : title(), R (0.0f, 96.0f, W, 36.0f), juce::Justification::centred, false);
                g.setFont (italicFont (16.0f));
                g.setColour (skc::text.withAlpha (0.85f));
                const juce::String msg = lastScore < 0 ? "It sleeps in the dark. Touch it, and it will wake. Once awake, it will demand more."
                                                       : "You fell behind at " + juce::String (lastDemand, 1) + " offerings a second. It will wait.";
                g.drawFittedText (msg, R (60.0f, 136.0f, W - 120.0f, 40.0f).toNearestInt(), juce::Justification::centred, 2, 1.0f);
                if (state == asleep)
                {
                    g.setColour (skc::dim);
                    g.setFont (bodyFont (11.0f));
                    g.drawText ("TOUCH THE RUNE TO WAKE IT  -  SPACE WORKS TOO", R (0.0f, 184.0f, W, 14.0f), juce::Justification::centred, false);
                }
            }
            paintWhisper (g);
        }

        float whisperY() const override { return 66.0f; }

        void down (P p, const juce::ModifierKeys& m) override
        {
            if (m.isPopupMenu()) return;
            if (state == asleep) { if (p.getDistanceFrom (C) < Rad * 1.25f) wake(); return; }
            if (state != awake) return;
            if (p.getDistanceFrom (C) > Rad * 1.25f) { combo = 0; return; }
            hit();
        }
        void action() override { if (state == asleep) wake(); else if (state == awake) hit(); }
        void rest() override { if (state == awake) { state = asleep; dread = 0.0f; } host.send (gnt::evRnState, 0.0f, 0.0f, 0.0f); }
        juce::MouseCursor cursorAt (P) const override { return juce::MouseCursor::CrosshairCursor; }

    private:
        enum State { asleep = 0, awake, dormant };
        struct Ring { float r = 0, a = 1; };
        const P C { 260.0f, 150.0f };
        static constexpr float Rad = 64.0f;

        int tier() const
        {
            static const int edges[7] = { 0, 10, 25, 50, 100, 200, 400 };
            int k = 0;
            for (int i = 0; i < 7; ++i) if (combo >= edges[i]) k = i;
            return k;
        }
        int mult() const { static const int m[7] = { 1, 2, 3, 5, 8, 12, 20 }; return m[tier()]; }

        float rate()
        {
            clicks.erase (std::remove_if (clicks.begin(), clicks.end(), [this] (float c) { return t - c > 1.5f; }), clicks.end());
            return (float) clicks.size() / 1.5f;
        }

        void wake()
        {
            state = awake; at = 0.0f; score = 0; combo = 0; dread = 0.0f; demand = 1.5f; clicks.clear(); nextWhisper = 6.0f;
            whisper ("It wakes.");
            pulse = 1.0f;
            rings.push_back ({ Rad, 1.0f });
        }

        void hit()
        {
            const int before = tier();
            combo = (t - lastHit < 0.6f) ? combo + 1 : 1;
            lastHit = t;
            clicks.push_back (t);
            score += juce::roundToInt ((float) mult() * (1.0f + demand * 0.5f));
            pulse = 1.0f;
            shake = std::min (10.0f, 2.0f + demand * 0.5f);
            rings.push_back ({ Rad * 0.6f, 1.0f });
            const auto col = skc::brass.interpolatedWith (skc::rust.brighter (0.2f), std::min (1.0f, demand / 14.0f));
            for (int i = 0; i < 6 + mult(); ++i)
            {
                const float a = rnd.nextFloat() * twoPi;
                fx.burst ({ C.x + std::cos (a) * Rad * 0.5f, C.y + std::sin (a) * Rad * 0.5f }, 1, col, 80.0f + 40.0f * (float) mult() * 0.3f, 0.7f);
            }
            host.send (gnt::evRnBite, (float) tier());
            if (tier() > before) whisper (juce::String::charToString (0xd7) + juce::String (mult()));
        }

        void devour()
        {
            host.send (gnt::evRnDevour);
            lastScore = score; lastDemand = demand;
            best = std::max (best, score);
            state = dormant; dormantT = 3.0f; combo = 0; dread = 100.0f;
            whisper ("It devours.");
            fx.burst (C, 40, skc::rust, 140.0f, 1.2f);
        }

        State state = asleep;
        float at = 0, demand = 1.5f, dread = 0, lastHit = -9, pulse = 0, shake = 0, spin = 0, dormantT = 0, nextWhisper = 6, lastDemand = 0;
        int score = 0, combo = 0, best = 0, lastScore = -1;
        std::vector<float> clicks;
        std::vector<Ring> rings;
    };
}
