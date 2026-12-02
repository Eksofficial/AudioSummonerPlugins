#pragma once

// The family's dark slate, for windows that draw their own panels (Temper and Prism's DARK key): a cool charcoal ground with a wash of ember
// from the middle down, panels with a nail in each corner and a small rune, keys and dials in the Rite style. No JUCE beyond graphics.

#include <juce_gui_basics/juce_gui_basics.h>
#include "Grimoire.h"
#include "SkTactile.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

namespace sk::slate
{
    inline const juce::Colour bg { 0xff131519 }, bg2 { 0xff1f2328 }, bgHi { 0xff2a2f36 }, line { 0xff353c44 }, ink { 0xffe9eaed }, dim { 0xff8f9299 },
                              ember { 0xffd9622e }, emberHi { 0xfff08a52 }, glow { 0xffff7a4a }, screen { 0xff0c0d10 }, well { 0xff16181c };

    // a soft round glow
    inline void halo (juce::Graphics& g, juce::Point<float> p, float radius, juce::Colour c, float alpha)
    {
        if (alpha <= 0.004f) return;
        g.setGradientFill (juce::ColourGradient (c.withAlpha (juce::jlimit (0.0f, 1.0f, alpha)), p.x, p.y, c.withAlpha (0.0f), p.x + radius, p.y, true));
        g.fillEllipse (p.x - radius, p.y - radius, radius * 2.0f, radius * 2.0f);
    }

    inline juce::Font font (float h) { return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h * 0.92f, juce::Font::bold)); }   // the title's face, everywhere

    // four gilt L-brackets with a diamond on each side, like the Rite windows
    inline void corners (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float len, float th)
    {
        g.setColour (c);
        const float x0 = r.getX(), y0 = r.getY(), x1 = r.getRight(), y1 = r.getBottom();
        g.fillRect (x0, y0, len, th);           g.fillRect (x0, y0, th, len);
        g.fillRect (x1 - len, y0, len, th);     g.fillRect (x1 - th, y0, th, len);
        g.fillRect (x0, y1 - th, len, th);      g.fillRect (x0, y1 - len, th, len);
        g.fillRect (x1 - len, y1 - th, len, th); g.fillRect (x1 - th, y1 - len, th, len);
        auto diamond = [&] (float cx, float cy) { juce::Path d; d.addQuadrilateral (cx, cy - 2.5f, cx + 2.5f, cy, cx, cy + 2.5f, cx - 2.5f, cy); g.fillPath (d); };
        diamond (x0 + len + 4.0f, y0 + th * 0.5f); diamond (x1 - len - 4.0f, y0 + th * 0.5f);
        diamond (x0 + len + 4.0f, y1 - th * 0.5f); diamond (x1 - len - 4.0f, y1 - th * 0.5f);
    }

    //==========================================================================
    // The haunting (DARK only). Everything here is slow, rare and quiet: a heartbeat in the glow, rust that runs, a prompt that types a word that is not there,
    // an eye in the hexagon, hairline cracks when a signal clips. The editors call tick() from their timers and draw with the helpers below.
    struct Haunt
    {
        double born = 0.0, nextWhisper = 0.0, whisperAt = -1.0e9, nextFlicker = 0.0, flickerAt = -1.0e9, nextBlink = 0.0, blinkAt = -1.0e9, lastCrack = -1.0e9, lastTick = 0.0;
        float level = 0.0f, eye = 0.0f, beatPhase = 0.0f;
        float rot = 0.0f, burst = 0.0f;          // rot: how corrupted the window is (0..1, creeps up with age and sound, spikes on a clip); burst: a corruption fit, 1 to 0 in about 0.6 s
        double nextBurst = 0.0, nextFace = 0.0, faceAt = -1.0e9;
        int whisperIx = 0, flickerIx = 0;
        juce::Random rnd;
        struct Crack { float x, y, ang; int seed; double born; };
        std::vector<Crack> cracks;

        static double now() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }
        void open()
        {
            const double t = now();
            born = lastTick = t; nextWhisper = t + 45.0 + 45.0 * rnd.nextDouble(); nextFlicker = t + 20.0 + 25.0 * rnd.nextDouble(); nextBlink = t + 5.0;
            nextBurst = t + 6.0 + 8.0 * rnd.nextDouble(); nextFace = t + 25.0 + 40.0 * rnd.nextDouble(); rot = burst = 0.0f; faceAt = -1.0e9;
            whisperAt = flickerAt = blinkAt = lastCrack = -1.0e9; level = eye = 0.0f; cracks.clear();
        }
        double age() const { return now() - born; }

        // call about 30 times a second with how loud the plugin is (0..1) and whether it clipped
        void tick (float lvl, bool clipped)
        {
            const double t = now(), dt = juce::jlimit (0.0, 0.2, t - lastTick); lastTick = t;
            level += (juce::jlimit (0.0f, 1.0f, lvl) - level) * (float) (1.0 - std::exp (-dt / 0.25));
            const float want = level > 0.015f ? 1.0f : 0.0f;                                   // the eye opens while there is sound, slowly
            eye += (want - eye) * (float) (1.0 - std::exp (-dt / (want > eye ? 0.6 : 1.5)));
            beatPhase = (float) std::fmod ((double) beatPhase + dt / 1.25, 1.0);                // 48 beats a minute
            {   // the rot: a creep with the age of the window (a third of the way in a quarter of an hour) and with how loud it is; a clip tears it open
                const float want = juce::jmin (1.0f, (float) (age() / 900.0) * 0.33f + level * 0.55f);
                rot += (want - rot) * (float) (1.0 - std::exp (-dt / 3.0));
                burst = juce::jmax (0.0f, burst - (float) (dt / 0.6));
                if (t > nextBurst) { burst = 1.0f; nextBurst = t + (11.0 + 14.0 * rnd.nextDouble()) / (1.0 + 2.5 * (double) rot); }
                if (t > nextFace) { faceAt = t; nextFace = t + 40.0 + 50.0 * rnd.nextDouble(); }
            }
            if (t > nextWhisper) { whisperAt = t; whisperIx = rnd.nextInt (16); nextWhisper = t + 60.0 + 70.0 * rnd.nextDouble(); }
            if (t > nextFlicker) { flickerAt = t; flickerIx = rnd.nextInt (64); nextFlicker = t + 30.0 + 40.0 * rnd.nextDouble(); }
            if (t > nextBlink) { blinkAt = t; nextBlink = t + 6.0 + 8.0 * rnd.nextDouble(); }
            if (clipped && t - lastCrack > 6.0)
            {
                lastCrack = t; burst = 1.0f; rot = juce::jmax (rot, 0.7f);
                if (cracks.size() >= 3) cracks.erase (cracks.begin());
                const int side = rnd.nextInt (4); const float u = 0.15f + 0.7f * rnd.nextFloat();
                Crack c { side == 1 ? 1.0f : (side == 3 ? 0.0f : u), side == 0 ? 0.0f : (side == 2 ? 1.0f : u), 0.0f, rnd.nextInt (100000), t };
                c.ang = std::atan2 (0.5f - c.y, 0.5f - c.x) + (rnd.nextFloat() - 0.5f) * 0.9f;
                cracks.push_back (c);
            }
            cracks.erase (std::remove_if (cracks.begin(), cracks.end(), [t] (const Crack& c) { return t - c.born > 32.0; }), cracks.end());
        }

        // the lub-dub, 0..1
        float beat() const
        {
            const float p = beatPhase;
            return std::exp (-std::pow ((p - 0.04f) / 0.05f, 2.0f)) + 0.6f * std::exp (-std::pow ((p - 0.26f) / 0.06f, 2.0f));
        }
        // how strong the ember of the window is now: a beat while it is quiet, the level while it plays
        float glow() const { return juce::jlimit (0.0f, 1.0f, 0.5f * level + 0.14f * (1.0f - juce::jmin (1.0f, level * 6.0f)) * beat()); }

        // the word the prompt is typing now ("" when it is idle): types, holds, then deletes
        juce::String prompt() const
        {
            static const char* const w[16] = { "IT IS LISTENING", "IT KNOWS YOUR NAME", "WHO IS IN THE SIGNAL", "THE ROOM IS NOT EMPTY", "LET IT IN", "IT WAS HERE BEFORE THE TRACK", "DO NOT MUTE IT", "ONE MORE PASS",
                                               "IT HAS YOUR VOICE", "DO NOT LOOK AT THE METER", "WE ARE THE NOISE FLOOR", "SOMETHING CLIPS FROM INSIDE", "IT IS LEARNING THE MIX", "NOBODY IS AT THE CONSOLE", "BEHIND THE LAST ECHO", "WHO TURNED IT UP" };
            const juce::String word = w[whisperIx & 15];
            const double t = now() - whisperAt, typeT = word.length() / 7.0, holdT = 2.6, delT = word.length() / 16.0;
            if (t < 0.0 || t > typeT + holdT + delT) return {};
            if (t < typeT) return word.substring (0, (int) (t * 7.0));
            if (t < typeT + holdT) return word;
            return word.substring (0, juce::jmax (0, word.length() - (int) ((t - typeT - holdT) * 16.0)));
        }
        // 0 or the index of the letter that is a rune just now (a flicker of a fifth of a second)
        int flicker (int len) const { const double t = now() - flickerAt; return (t >= 0.0 && t < 0.22 && len > 0) ? flickerIx % len : -1; }
        // 0 to 1: a face in the static of a screen (a flash of a quarter of a second, a stutter, then gone)
        float faceAmt() const
        {
            const double t = now() - faceAt; if (t < 0.0 || t > 0.32) return 0.0f;
            return (std::fmod (t, 0.08) < 0.055 ? 1.0f : 0.25f) * (float) (1.0 - t / 0.32);
        }
        // the eye: how open (0 to 1), after the blinks
        float eyeOpen() const
        {
            const double t = now() - blinkAt; float o = eye;
            if (t >= 0.0 && t < 0.28) o *= (float) std::abs (t - 0.14) / 0.14f;
            return o;
        }
    };
    inline Haunt& haunt() { static Haunt h; return h; }

    // text eaten by a corruption fit: some letters turn into noise, a different set about nine times a second (a label that is not in a fit comes back whole)
    inline juce::String corrupt (const juce::String& s, int salt = 0)
    {
        const auto& h = haunt();
        const float p = h.burst * (0.10f + 0.40f * h.rot);
        if (p < 0.012f || s.isEmpty()) return s;
        static const char noise[] = "#%&@/\\|<>?!*=+~";
        unsigned q = (unsigned) (Haunt::now() * 9.0) * 2654435761u + (unsigned) salt * 40503u + (unsigned) s.hashCode();
        juce::String o;
        for (int i = 0; i < s.length(); ++i)
        {
            q ^= q << 13; q ^= q >> 17; q ^= q << 5;
            o += (s[i] != ' ' && (q % 1000u) < (unsigned) (p * 1000.0f)) ? juce::String::charToString ((juce::juce_wchar) noise[(q >> 10) % (sizeof (noise) - 1)]) : s.substring (i, i + 1);
        }
        return o;
    }
    inline const juce::Colour blood { 0xff7a1218 };

    // a nail: a dark iron head hammered in, a hard little shadow, a glint and a thread of rust running down from it (the seed turns the hammering a little)
    inline void nail (juce::Graphics& g, juce::Point<float> c, float r, int seed)
    {
        const float tilt = 0.35f * (float) ((seed * 37) % 7 - 3) / 3.0f;
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillEllipse (c.x - r + 0.8f, c.y - r + 1.6f, r * 2.0f, r * 2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff7a7e86), c.x - r * 0.5f, c.y - r * 0.6f, juce::Colour (0xff1c1e22), c.x + r * 0.7f, c.y + r * 0.8f, false));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.9f);
        // a flat head with a bevel: an inner ring, and a glint
        g.setColour (juce::Colour (0xff3a3d44)); g.drawEllipse (c.x - r * 0.62f, c.y - r * 0.62f, r * 1.24f, r * 1.24f, 0.8f);
        g.setColour (juce::Colours::white.withAlpha (0.38f)); g.fillEllipse (c.x - r * 0.5f + tilt, c.y - r * 0.55f, r * 0.45f, r * 0.3f);
        // rust: a short, faint streak below, off to one side
        // it seeps: each thread runs a little further the longer the window has been open (about a pixel every five seconds, to 34 more)
        const float len = 10.0f + (float) (seed % 4) * 2.0f + juce::jmin (34.0f, (float) haunt().age() * (0.12f + 0.04f * (float) (seed % 5)));
        juce::ColourGradient rust (ember.withAlpha (0.35f), c.x, c.y + r, ember.withAlpha (0.0f), c.x, c.y + r + len, false);
        g.setGradientFill (rust); g.fillRect (c.x - 0.7f + tilt * 3.0f, c.y + r * 0.6f, 1.4f, len);
    }
    inline void nails (juce::Graphics& g, juce::Rectangle<float> r, float inset, float radius, int seed)
    {
        nail (g, { r.getX() + inset, r.getY() + inset }, radius, seed);
        nail (g, { r.getRight() - inset, r.getY() + inset }, radius, seed + 1);
        nail (g, { r.getX() + inset, r.getBottom() - inset }, radius, seed + 2);
        nail (g, { r.getRight() - inset, r.getBottom() - inset }, radius, seed + 3);
    }

    // a small rune (one of twelve), stroked
    inline void rune (juce::Graphics& g, juce::Point<float> c, int glyph, float scale, juce::Colour col)
    {
        auto p = tactile::runePath (glyph, scale);
        p.applyTransform (juce::AffineTransform::translation (c.x, c.y));
        g.setColour (col); g.strokePath (p, juce::PathStrokeType (1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // the window: slate, a wash of ember from the middle down, gilt corners
    inline void backdrop (juce::Graphics& g, juce::Rectangle<float> b)
    {
        g.setColour (bg); g.fillRect (b);
        const auto t = ember.darker (0.7f);
        const float a = 0.40f + 0.30f * haunt().glow();                                      // the glow breathes: a heartbeat when it is quiet, the level when it plays
        juce::ColourGradient wash (t.withAlpha (0.0f), 0.0f, b.getY(), t.withAlpha (juce::jmin (0.8f, a)), 0.0f, b.getBottom(), false);
        wash.addColour (0.42, t.withAlpha (0.0f));
        g.setGradientFill (wash); g.fillRect (b);
        {   // the edges of the window go the colour of old blood, and pulse with the heart; more the more it has rotted
            const auto& h = haunt();
            const float a2 = 0.05f + 0.22f * h.rot + h.beat() * (0.03f + 0.12f * h.rot) + 0.25f * h.burst;
            juce::ColourGradient vg (blood.withAlpha (0.0f), b.getCentreX(), b.getCentreY(), blood.withAlpha (juce::jmin (0.6f, a2)), b.getX(), b.getY(), true);
            vg.addColour (juce::jlimit (0.3, 0.9, 0.75 - (double) h.rot * 0.2), blood.withAlpha (0.0f));
            g.setGradientFill (vg); g.fillRect (b);
        }
    }
    // the window's own nails (drawn with the panels, which are cached)
    inline void windowNails (juce::Graphics& g, juce::Rectangle<float> b) { nails (g, b, 12.0f, 5.0f, 11); }

    // blood running down from the top edge of a panel: a few threads with a bead on the end, longer the longer the window has been open and the more it has rotted
    // (the panels are drawn again every 20 s, so they creep)
    inline void drips (juce::Graphics& g, juce::Rectangle<float> r, int seed)
    {
        if (r.getWidth() < 90.0f) return;
        const float grow = 0.35f + 0.65f * juce::jmin (1.0f, (float) haunt().age() / 600.0f) + haunt().rot * 0.9f;
        juce::Random rn (seed);
        const int n = 1 + rn.nextInt (3);
        for (int i = 0; i < n; ++i)
        {
            const float x = r.getX() + 22.0f + rn.nextFloat() * (r.getWidth() - 44.0f), len = (5.0f + rn.nextFloat() * 14.0f) * grow, w = 1.2f + rn.nextFloat() * 0.9f;
            g.setGradientFill (juce::ColourGradient (blood.withAlpha (0.75f), x, r.getY(), blood.darker (0.4f).withAlpha (0.5f), x, r.getY() + len, false));
            g.fillRect (x - w * 0.5f, r.getY() + 0.5f, w, len);
            g.setColour (blood.withAlpha (0.8f)); g.fillEllipse (x - w * 1.1f, r.getY() + len - w * 0.4f, w * 2.2f, w * 2.8f);
        }
    }

    // a panel: charcoal, a soft shadow, a faint rim, a nail in each corner and a rune at the top
    inline void panel (juce::Graphics& g, juce::Rectangle<float> r, float rad = 10.0f)
    {
        for (int i = 3; i >= 1; --i) { g.setColour (juce::Colours::black.withAlpha (0.10f)); g.fillRoundedRectangle (r.expanded ((float) i * 1.2f).translated (0.0f, 1.5f + (float) i), rad + (float) i * 1.2f); }
        g.setGradientFill (juce::ColourGradient (bg2.brighter (0.05f), 0.0f, r.getY(), bg2.darker (0.06f), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        nails (g, r, 8.0f, 3.2f, (int) r.getX() + (int) r.getY());
        drips (g, r, (int) r.getX() * 13 + (int) r.getY());
        if (r.getWidth() > 120.0f && r.getHeight() > 40.0f)
            rune (g, { r.getCentreX(), r.getY() + 7.0f }, ((int) r.getX() * 7 + (int) r.getY() * 3) / 5, 0.6f, ember.withAlpha (0.45f));
    }

    // an inset for readouts and groups
    inline void inset (juce::Graphics& g, juce::Rectangle<float> r, float rad = 9.0f)
    {
        g.setColour (well); g.fillRoundedRectangle (r, rad);
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f)); g.drawRoundedRectangle (r.reduced (1.5f), rad - 1.0f, 1.0f);
    }

    // an eye in the hexagon: an almond, an ember iris and a slit pupil. look is where it looks, -1..1 each way
    inline void eye (juce::Graphics& g, juce::Point<float> c, float w, float open, juce::Point<float> look)
    {
        const float h = w * 0.30f * open;
        if (open < 0.03f) { g.setColour (ember.withAlpha (0.35f)); g.drawLine (c.x - w * 0.5f, c.y, c.x + w * 0.5f, c.y, 1.0f); return; }
        juce::Path a; a.startNewSubPath (c.x - w * 0.5f, c.y);
        a.quadraticTo (c.x, c.y - h * 2.0f, c.x + w * 0.5f, c.y); a.quadraticTo (c.x, c.y + h * 2.0f, c.x - w * 0.5f, c.y); a.closeSubPath();
        g.setColour (juce::Colours::black.withAlpha (0.75f)); g.fillPath (a);
        {
            juce::Graphics::ScopedSaveState keep (g);
            g.reduceClipRegion (a);
            const float ir = juce::jmin (h * 1.15f, w * 0.17f), ix = c.x + look.x * w * 0.16f, iy = c.y + look.y * h * 0.5f;
            g.setGradientFill (juce::ColourGradient (emberHi, ix, iy, ember.darker (0.5f), ix + ir, iy + ir, true));
            g.fillEllipse (ix - ir, iy - ir, ir * 2.0f, ir * 2.0f);
            g.setColour (juce::Colours::black); g.fillEllipse (ix - ir * 0.22f, iy - ir * 0.8f, ir * 0.44f, ir * 1.6f);
        }
        g.setColour (ember.withAlpha (0.85f)); g.strokePath (a, juce::PathStrokeType (1.0f));
    }

    // hairline cracks across a screen (r), growing from an edge, healing over half a minute
    inline void cracks (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const double t = Haunt::now();
        for (const auto& c : haunt().cracks)
        {
            const double age = t - c.born;
            const float grow = (float) juce::jlimit (0.0, 1.0, age / 0.5), fade = age < 5.0 ? 1.0f : (float) juce::jmax (0.0, 1.0 - (age - 5.0) / 25.0);
            if (fade <= 0.01f) continue;
            juce::Random rn (c.seed);
            const float step = juce::jmin (r.getWidth(), r.getHeight()) * 0.07f;
            struct Tip { juce::Point<float> p; float a; int left; };
            std::vector<Tip> tips { { { r.getX() + c.x * r.getWidth(), r.getY() + c.y * r.getHeight() }, c.ang, 12 } };
            juce::Path path; int seg = 0; const int maxSeg = (int) (grow * 30.0f);
            while (! tips.empty() && seg < maxSeg)
            {
                auto tp = tips.back(); tips.pop_back();
                path.startNewSubPath (tp.p);
                for (; tp.left > 0 && seg < maxSeg; --tp.left, ++seg)
                {
                    tp.a += (rn.nextFloat() - 0.5f) * 0.9f;
                    tp.p += juce::Point<float> (std::cos (tp.a), std::sin (tp.a)) * step * (0.6f + 0.8f * rn.nextFloat());
                    path.lineTo (tp.p);
                    if (rn.nextFloat() < 0.22f && tips.size() < 4) tips.push_back ({ tp.p, tp.a + (rn.nextBool() ? 0.8f : -0.8f), tp.left / 2 });
                }
            }
            g.setColour (ember.withAlpha (0.16f * fade)); g.strokePath (path, juce::PathStrokeType (1.0f), juce::AffineTransform::translation (0.8f, 0.8f));
            g.setColour (ink.withAlpha (0.26f * fade)); g.strokePath (path, juce::PathStrokeType (0.8f));
        }
    }

    // eyes in the dark margins of the window (the bottom strip and the two sides): one opens about every 45 s and more as it rots; they blink out of step and
    // all look at the mouse. mouse is in the window's own coordinates, inside says whether it is over the window.
    inline void watchers (juce::Graphics& g, juce::Rectangle<float> b, juce::Point<float> mouse, bool inside)
    {
        const auto& h = haunt();
        const int n = juce::jmin (12, (int) (h.age() / 45.0) + (int) (h.rot * 11.0f)), cap = juce::jmin (n, 12);
        if (cap <= 0) return;
        static const float spot[12][2] = { { 0.05f, 1.0f }, { 0.95f, 1.0f }, { 0.13f, 1.0f }, { 0.87f, 1.0f }, { 0.0f, 0.55f }, { 1.0f, 0.62f },
                                           { 0.21f, 1.0f }, { 0.79f, 1.0f }, { 0.0f, 0.82f }, { 1.0f, 0.34f }, { 0.29f, 1.0f }, { 0.71f, 1.0f } };
        const double t = Haunt::now();
        for (int i = 0; i < cap; ++i)
        {
            const float fx = spot[i][0], fy = spot[i][1];
            const juce::Point<float> c (fx <= 0.0f ? b.getX() + 8.0f : (fx >= 1.0f ? b.getRight() - 8.0f : b.getX() + fx * b.getWidth()), fy >= 1.0f ? b.getBottom() - 8.0f : b.getY() + fy * b.getHeight());
            const float age = (float) (h.age() - 45.0 * i), open0 = juce::jlimit (0.0f, 1.0f, age / 3.0f);          // each eye opens slowly
            if (open0 <= 0.0f && h.rot * 11.0f < (float) i) continue;
            const double ph = std::fmod (t * (0.11 + 0.013 * i) + 0.37 * i, 1.0);
            const float blink = ph < 0.035 ? (float) std::abs (ph - 0.0175) / 0.0175f : 1.0f;
            juce::Point<float> look (std::sin ((float) t * 0.3f + (float) i) * 0.4f, 0.2f);
            if (inside) { const auto d = mouse - c; const float len = std::max (1.0f, std::sqrt (d.x * d.x + d.y * d.y)); look = { d.x / len, d.y / len }; }
            eye (g, c, 12.0f + 0.4f * (float) (i % 3), juce::jmax (0.35f, open0) * blink * (1.0f - 0.35f * h.burst), look);
        }
    }

    // a heading in which one letter turns into a rune for a moment (call right after drawing the text): `at` is the text's left edge and baseline box
    inline void flickerRune (juce::Graphics& g, const juce::Font& f, const juce::String& text, juce::Rectangle<float> box, juce::Colour screenCol)
    {
        const int ix = haunt().flicker (text.length());
        if (ix < 0 || text[ix] == ' ' || text[ix] == '>' ) return;
        const float x0 = box.getX() + f.getStringWidthFloat (text.substring (0, ix)), cw = f.getStringWidthFloat (text.substring (ix, ix + 1));
        const juce::Rectangle<float> cell (x0, box.getCentreY() - f.getHeight() * 0.5f, cw, f.getHeight());
        g.setColour (screenCol); g.fillRect (cell);
        g.setColour (ember.withAlpha (0.9f));
        auto p = tactile::runePath (ix, juce::jmin (1.0f, cell.getHeight() / 11.0f));
        p.applyTransform (juce::AffineTransform::translation (cell.getCentreX(), cell.getCentreY()));
        g.strokePath (p, juce::PathStrokeType (1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // a key: charcoal, a hairline rim; lit it takes the colour and a glow
    inline void key (juce::Graphics& g, juce::Rectangle<float> b, const juce::String& text, float fontH, bool on, bool over, bool down, juce::Colour lit)
    {
        const auto face = b.withTrimmedTop (down ? 1.0f : 0.0f);
        if (on) { g.setColour (lit.withAlpha (0.20f)); g.fillRoundedRectangle (face.expanded (1.5f), 7.0f); }
        g.setGradientFill (juce::ColourGradient ((on ? lit.darker (0.55f) : (over ? bgHi.brighter (0.08f) : bgHi)), face.getX(), face.getY(),
                                                 (on ? lit.darker (0.8f) : bg2), face.getX(), face.getBottom(), false));
        g.fillRoundedRectangle (face, 5.0f);
        g.setColour (on ? lit.withAlpha (0.9f) : (over ? ember.withAlpha (0.7f) : line)); g.drawRoundedRectangle (face.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (on ? lit.brighter (0.6f) : ink);
        g.setFont (font (fontH * 0.95f).withExtraKerningFactor (0.06f));
        g.drawText (text.toUpperCase(), face.reduced (2.0f, 0.0f), juce::Justification::centred, true);
    }

    // the family's dial (the Rite plugins'): a thin track with seven ticks round it, a glowing ember arc to the value with a bead at its tip, the value in the
    // middle (a choice: a dot on each step and the word). R is the radius of the ring; the ticks reach R + 7, the dark disc behind R + 5.
    inline void riteDial (juce::Graphics& g, juce::Point<float> c, float R, float norm, const juce::String& text, bool choice, int nChoices, int cur)
    {
        const float from = -juce::MathConstants<float>::pi * 0.75f, to = juce::MathConstants<float>::pi * 0.75f;
        auto pt = [&] (float r, float a) { return juce::Point<float> (c.x + std::sin (a) * r, c.y - std::cos (a) * r); };
        auto arc = [&] (float a0, float a1, juce::Colour col, float w)
        {
            juce::Path p; p.addCentredArc (c.x, c.y, R, R, 0.0f, a0, a1, true);
            g.setColour (col); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        g.setColour (bg.withAlpha (0.88f)); g.fillEllipse (c.x - R - 5.0f, c.y - R - 5.0f, (R + 5.0f) * 2.0f, (R + 5.0f) * 2.0f);
        halo (g, c, R * 1.7f, glow, 0.10f);
        arc (from, to, line, 1.8f);
        for (int t = 0; t <= 6; ++t)
        {
            const float a = from + (to - from) * (float) t / 6.0f; const auto p0 = pt (R + 4.0f, a), p1 = pt (R + 7.0f, a);
            g.setColour (line.withAlpha (0.9f)); g.drawLine (p0.x, p0.y, p1.x, p1.y, 1.0f);
        }
        if (choice)
        {
            const int n = std::max (2, nChoices);
            for (int i = 0; i < n; ++i)
            {
                const auto q = pt (R, from + (to - from) * (float) i / (float) (n - 1)); const float rr = i == cur ? 3.2f : 1.8f;
                g.setColour (i == cur ? emberHi : line); g.fillEllipse (q.x - rr, q.y - rr, rr * 2.0f, rr * 2.0f);
            }
        }
        else
        {
            const float a1 = from + (to - from) * norm;
            if (norm > 0.003f) { arc (from, a1, ember.withAlpha (0.55f), 5.0f); arc (from, a1, emberHi, 2.2f); }
            const auto tip = pt (R, a1);
            halo (g, tip, 9.0f, glow, 0.7f);
            g.setColour (juce::Colour (0xffefe3cf)); g.fillEllipse (tip.x - 2.6f, tip.y - 2.6f, 5.2f, 5.2f);
        }
        g.setColour (juce::Colour (0xffefe3cf).withAlpha (0.92f));
        if (choice) { g.setFont (font (9.5f)); g.drawFittedText (text.toUpperCase(), juce::Rectangle<float> (c.x - R * 0.95f, c.y - 11.0f, R * 1.9f, 22.0f).toNearestInt(), juce::Justification::centred, 2, 0.7f); }
        else { g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), text.length() > 6 ? 8.5f : 10.0f, juce::Font::bold))); g.drawText (text, juce::Rectangle<float> (c.x - R * 1.0f, c.y - 7.0f, R * 2.0f, 14.0f), juce::Justification::centred, false); }
    }

    // a dial: a thin track, an ember arc, a charcoal cap with a lit pointer
    inline void dial (juce::Graphics& g, juce::Point<float> c, float R, float n)
    {
        auto dir = [] (float t) { const float a = juce::degreesToRadians (-135.0f + 270.0f * t); return juce::Point<float> (std::sin (a), -std::cos (a)); };
        const float ringR = R * 0.82f, ringW = R * 0.14f, capR = R * 0.60f;
        g.setColour (line);
        for (float t : { 0.0f, 0.5f, 1.0f }) { const auto d = dir (t); g.drawLine (c.x + d.x * R * 0.9f, c.y + d.y * R * 0.9f, c.x + d.x * R * 1.06f, c.y + d.y * R * 1.06f, 1.4f); }
        juce::Path track; track.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.strokePath (track, juce::PathStrokeType (ringW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (n > 0.002f)
        {
            juce::Path arc; arc.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (-135.0f + 270.0f * n), true);
            g.setColour (ember.withAlpha (0.35f)); g.strokePath (arc, juce::PathStrokeType (ringW * 1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (emberHi); g.strokePath (arc, juce::PathStrokeType (ringW * 0.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        for (int i = 4; i >= 1; --i) { const float e = (float) i * 1.4f; g.setColour (juce::Colours::black.withAlpha (0.07f)); g.fillEllipse (c.x - capR - e, c.y - capR - e + 2.5f, (capR + e) * 2.0f, (capR + e) * 2.0f); }
        g.setGradientFill (juce::ColourGradient (bgHi.brighter (0.1f), c.x - capR * 0.5f, c.y - capR, bg.darker (0.2f), c.x + capR * 0.5f, c.y + capR, false));
        g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
        g.setColour (line.brighter (0.3f)); g.drawEllipse (c.x - capR + 0.5f, c.y - capR + 0.5f, capR * 2.0f - 1.0f, capR * 2.0f - 1.0f, 1.0f);
        const auto d = dir (n);
        g.setColour (glow.withAlpha (0.35f)); g.drawLine (c.x + d.x * capR * 0.45f, c.y + d.y * capR * 0.45f, c.x + d.x * capR * 0.88f, c.y + d.y * capR * 0.88f, 4.5f);
        g.setColour (juce::Colour (0xffefe3cf)); g.drawLine (c.x + d.x * capR * 0.45f, c.y + d.y * capR * 0.45f, c.x + d.x * capR * 0.88f, c.y + d.y * capR * 0.88f, 2.2f);
    }

    // The CRT look for a dark screen: the content is drawn with a slight glow (a few faint offset copies) and a little extra brightness, then heavy scanlines, a soft band rolling
    // down, a breathing brightness, speckle, a vignette, and now and then (6 to 10 s, a different time on each screen, 'id') a glitch: the picture jumps sideways and a band tears.
    inline void crtScreen (juce::Graphics& g, juce::Rectangle<float> in, juce::Colour screenCol, const void* id, const std::function<void (juce::Graphics&)>& content)
    {
        const unsigned ph = (unsigned) ((size_t) id >> 4) % 97u;
        const double ct = juce::Time::getMillisecondCounterHiRes() * 0.001 + (double) ph, cyc = 6.5 + (double) (ph % 5), gp = std::fmod (ct, cyc);
        const double ga = gp < 0.18 ? 1.0 - gp / 0.18 : 0.0;
        const float gy = (float) std::fmod (ct * 13.0, 1.0);
        {   // the picture, with its glow: faint copies a pixel and a half either side lift the bright parts and soften them
            juce::Graphics::ScopedSaveState s2 (g);
            g.addTransform (juce::AffineTransform::translation ((float) (std::sin (ct * 90.0) * 2.0 * ga), 0.0f));
            content (g);
            g.beginTransparencyLayer (0.2f);
            for (auto d : { juce::Point<float> (0, 0), { 1.6f, 0 }, { -1.6f, 0 }, { 0, 1.4f }, { 0, -1.4f } })
            { juce::Graphics::ScopedSaveState s3 (g); g.addTransform (juce::AffineTransform::translation (d.x, d.y)); content (g); }
            g.endTransparencyLayer();
        }
        {   // the rot: the picture splits into a red and a cyan ghost, and in a fit slabs of it slide sideways; a face looks out of the static now and then
            const auto& H = haunt();
            const float rot = H.rot, burst = H.burst;
            if (rot > 0.08f || burst > 0.02f)
            {
                const int iw = juce::jmax (1, (int) in.getWidth()), ih = juce::jmax (1, (int) in.getHeight());
                juce::Image img (juce::Image::ARGB, iw, ih, true);
                { juce::Graphics ig (img); ig.addTransform (juce::AffineTransform::translation (-in.getX(), -in.getY())); content (ig); }
                const float sp = 0.8f + 2.2f * rot + 5.0f * burst, al = juce::jmin (0.6f, 0.07f + 0.22f * rot + 0.3f * burst);
                g.setColour (juce::Colour (0xffff2418).withAlpha (al)); g.drawImage (img, in.getX() - sp, in.getY(), (float) iw, (float) ih, 0, 0, iw, ih, true);
                g.setColour (juce::Colour (0xff18d8e8).withAlpha (al * 0.8f)); g.drawImage (img, in.getX() + sp, in.getY(), (float) iw, (float) ih, 0, 0, iw, ih, true);
                if (burst > 0.04f)
                {
                    juce::Random rn ((int) (ct * 16.0) + (int) ph);
                    const int n = 1 + (int) (burst * 3.0f + rot * 3.0f);
                    for (int i = 0; i < n; ++i)
                    {
                        const juce::Rectangle<float> slab (in.getX(), in.getY() + rn.nextFloat() * (in.getHeight() - 14.0f), in.getWidth(), 3.0f + rn.nextFloat() * 12.0f);
                        const float dx = (rn.nextFloat() - 0.5f) * (10.0f + 40.0f * burst);
                        juce::Graphics::ScopedSaveState sl (g); g.reduceClipRegion (slab.toNearestInt());
                        g.setColour (screenCol); g.fillRect (slab);
                        g.drawImageAt (img, (int) (in.getX() + dx), (int) in.getY());
                        if (rn.nextInt (3) == 0) { g.setColour (sk::slate::blood.withAlpha (0.35f)); g.fillRect (slab); }
                    }
                }
            }
            if (const float fa = H.faceAmt(); fa > 0.0f && (ph & 1u) == 0u)
            {
                const float fh = juce::jmin (in.getHeight() * 0.9f, in.getWidth() * 0.5f), fw = fh * 0.62f;
                const auto c = in.getCentre();
                g.setColour (juce::Colour (0xffd8d8d0).withAlpha (0.16f * fa)); g.fillEllipse (c.x - fw * 0.5f, c.y - fh * 0.5f, fw, fh);
                g.setColour (juce::Colours::black.withAlpha (0.85f * fa));
                g.fillEllipse (c.x - fw * 0.30f, c.y - fh * 0.16f, fw * 0.22f, fh * 0.17f); g.fillEllipse (c.x + fw * 0.08f, c.y - fh * 0.16f, fw * 0.22f, fh * 0.17f);
                juce::Path mouth; mouth.startNewSubPath (c.x - fw * 0.22f, c.y + fh * 0.22f);
                for (int i = 1; i <= 8; ++i) mouth.lineTo (c.x - fw * 0.22f + fw * 0.44f * (float) i / 8.0f, c.y + fh * (0.22f + ((i & 1) ? 0.05f : 0.0f)));
                g.strokePath (mouth, juce::PathStrokeType (1.6f));
                g.setColour (juce::Colour (0xffff3020).withAlpha (0.9f * fa));
                g.fillEllipse (c.x - fw * 0.22f, c.y - fh * 0.09f, 2.4f, 2.4f); g.fillEllipse (c.x + fw * 0.16f, c.y - fh * 0.09f, 2.4f, 2.4f);
            }
        }
        if (ga > 0.0)
        {
            const auto band = juce::Rectangle<float> (in.getX(), in.getY() + gy * (in.getHeight() - 14.0f), in.getWidth(), 6.0f + 10.0f * (float) ga);
            juce::Graphics::ScopedSaveState s3 (g); g.reduceClipRegion (band.toNearestInt());
            g.setColour (screenCol); g.fillRect (band);
            g.addTransform (juce::AffineTransform::translation ((gy > 0.5f ? 9.0f : -9.0f) * (float) ga, 0.0f)); content (g);
        }
        g.setColour (juce::Colours::black.withAlpha (0.25f));                                         // heavy scanlines
        for (float y = in.getY() + 1.0f; y < in.getBottom(); y += 3.0f) g.fillRect (in.getX(), y, in.getWidth(), 1.6f);
        g.setColour (juce::Colours::white.withAlpha (0.03f));
        for (float y = in.getY() + 2.5f; y < in.getBottom(); y += 3.0f) g.fillRect (in.getX(), y, in.getWidth(), 0.6f);
        const float bh = in.getHeight() * 0.3f, by = in.getY() - bh + (float) std::fmod (ct / 5.5, 1.0) * (in.getHeight() + bh);      // a soft bright band rolls down
        { juce::ColourGradient gr (juce::Colours::transparentWhite, 0.0f, by, juce::Colours::transparentWhite, 0.0f, by + bh, false); gr.addColour (0.5, juce::Colours::white.withAlpha (0.06f)); g.setGradientFill (gr); g.fillRect (in.getX(), by, in.getWidth(), bh); }
        g.setColour (juce::Colours::black.withAlpha (juce::jlimit (0.0f, 0.12f, 0.025f + 0.03f * (float) (std::sin (ct * 61.0) * std::sin (ct * 17.0)))));   // the brightness breathes
        g.fillRect (in);
        const int seed = (int) (ct * 30.0);                                                           // speckle
        for (int i = 0, ns = 14 + (int) (90.0f * haunt().rot) + (int) (200.0f * haunt().burst); i < ns; ++i)
        {
            unsigned h = (unsigned) (seed * 7919 + i * 104729); h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.fillRect (in.getX() + (float) (h % (unsigned) juce::jmax (1, (int) in.getWidth())), in.getY() + (float) ((h >> 11) % (unsigned) juce::jmax (1, (int) in.getHeight())), 1.4f, 1.0f);
        }
        g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, in.getCentreX(), in.getCentreY(), juce::Colours::black.withAlpha (0.42f), in.getX(), in.getY(), true));
        g.fillRect (in);
    }
}
