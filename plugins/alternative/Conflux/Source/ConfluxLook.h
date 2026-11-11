#pragma once

// Shared look for the Conflux window and its panels (JUCE side): the palette, the four discipline colours,
// and the glyph of each Invocation (its key becomes a pattern on a ring of 8 points, the same every time).

#include "ConfluxParamTable.h"
#include "SkRite.h"
#include <cmath>
#include <cstdint>

namespace cfx::look
{
    constexpr float kPi = 3.14159265f, kTwoPi = 6.2831853f;

    inline const juce::Colour kBg      { 0xff06080b };
    inline const juce::Colour kPanel   { 0xff0d1316 };
    inline const juce::Colour kLine    { 0xff22302f };
    inline const juce::Colour kInk     { 0xffe4dcc8 };
    inline const juce::Colour kDim     { 0xff8f9288 };
    inline const juce::Colour kGold    { 0xffd0a64f };
    inline const juce::Colour kGoldHi  { 0xffeed99a };
    inline const juce::Colour kTeal    { 0xff2fb9a8 };
    inline const juce::Colour kViolet  { 0xff8a63d2 };
    inline const juce::Colour kVioletHi{ 0xffb79bf0 };

    // 0 Space (teal), 1 Time (violet), 2 Matter (gold), 3 Form (bone)
    inline int disciplineOf (int inv)
    {
        const juce::String d (kInvDisc[inv]);
        return d == "Space" ? 0 : (d == "Time" ? 1 : (d == "Matter" ? 2 : 3));
    }
    inline juce::Colour disciplineColour (int d)
    {
        static const juce::Colour c[4] = { juce::Colour (0xff2fb9a8), juce::Colour (0xff8a63d2), juce::Colour (0xffd0a64f), juce::Colour (0xffd9d2c0) };
        return c[juce::jlimit (0, 3, d)];
    }
    inline juce::Colour invColour (int inv) { return disciplineColour (disciplineOf (inv)); }

    // call once before painting anything: sets the kit palette the Node dials, buttons and rows use
    inline void applyPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system) P.panel = juce::Colour (0xff0e1618); P.line = kLine; P.ink = kInk; P.dim = kDim;
        P.accent = kGold; P.accent2 = kGoldHi; P.glow = kTeal;
    }

    inline uint32_t hashKey (const char* s)
    {
        uint32_t h = 2166136261u;
        for (; *s != 0; ++s) { h ^= (uint32_t) (unsigned char) *s; h *= 16777619u; }
        return h;
    }

    // The glyph of an Invocation: a polygon through 3 to 5 of 8 points on a ring, with dots at the corners.
    inline void drawGlyph (juce::Graphics& g, int inv, juce::Point<float> c, float r, juce::Colour col, float alpha = 1.0f)
    {
        uint32_t s = hashKey (kInvKeys[inv]);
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
        juce::Path p;
        for (int i = 0; i < count; ++i)
        {
            const float a = (float) pts[i] / 8.0f * kTwoPi;
            const float x = c.x + std::sin (a) * r, y = c.y - std::cos (a) * r;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        p.closeSubPath();
        g.setColour (col.withAlpha (alpha));
        g.strokePath (p, juce::PathStrokeType (th, juce::PathStrokeType::mitered));
        for (int i = 0; i < count; ++i)
        {
            const float a = (float) pts[i] / 8.0f * kTwoPi, dr = juce::jmax (1.2f, r * 0.11f);
            g.fillEllipse (c.x + std::sin (a) * r - dr, c.y - std::cos (a) * r - dr, dr * 2.0f, dr * 2.0f);
        }
        const float cr = juce::jmax (1.2f, r * 0.1f);
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);
    }
}
