#pragma once

// Where things are on a card: the sizes of a card, its jacks and its dials. The window draws with these, and the preset layouts are worked out with them
// (tests/gen_layouts.cpp), so a cable's path and a card's place are the same in both. No JUCE here.

#include <algorithm>
#include <cmath>
#include <string>

namespace cfl::lay
{
    struct Pt { float x, y; };
    struct Box { float x, y, w, h; bool contains (Pt p) const { return p.x >= x && p.x <= x + w && p.y >= y && p.y <= y + h; } };

    constexpr float kCardW = 210.0f, kHead = 44.0f, kRow = 24.0f, kKnobRow = 70.0f, kDialR = 15.0f;
    constexpr float kCompW = 120.0f, kCompH = 66.0f, kCompHead = 22.0f, kCompDial = 0.7f;      // the two tiny cards (Atten, Invert) fit between modules

    inline bool compact (const std::string& type) { return type == "atten" || type == "invert"; }
    inline float widgetHeight (const std::string& type) { return type == "morse" ? 24.0f : type == "runes" ? 84.0f : type == "sigil" ? 76.0f : type == "nave" ? 40.0f : 0.0f; }
    inline float dialScale (const std::string& type) { return compact (type) ? kCompDial : 1.0f; }

    inline float cardW (const std::string& type) { return compact (type) ? kCompW : kCardW; }
    inline float cardH (const std::string& type, int nIns, int nOuts, int nParams)
    {
        if (compact (type)) return kCompH;
        const int rows = std::max (nIns, nOuts), knobRows = (nParams + 3) / 4;
        return kHead + (float) rows * kRow + 6.0f + (float) knobRows * kKnobRow + widgetHeight (type) + 4.0f;
    }
    inline float headH (const std::string& type) { return compact (type) ? kCompHead : kHead; }

    // a jack on the left (input) or right (output) edge
    inline Pt jack (Pt card, const std::string& type, int port, bool isOut)
    {
        const float w = cardW (type);
        if (compact (type)) return { isOut ? card.x + w : card.x, card.y + kCompHead + 22.0f };
        return { isOut ? card.x + w : card.x, card.y + kHead + (float) port * kRow + kRow * 0.5f };
    }
    // the middle of dial k
    inline Pt knob (Pt card, const std::string& type, int nIns, int nOuts, int k)
    {
        if (compact (type)) return { card.x + kCompW * 0.5f, card.y + kCompHead + 22.0f };
        const int rows = std::max (nIns, nOuts);
        const float top = card.y + kHead + (float) rows * kRow + 6.0f;
        return { card.x + kCardW / 8.0f + (float) (k % 4) * kCardW / 4.0f, top + (float) (k / 4) * kKnobRow + 27.0f };
    }
    // the small jack by dial k: patch anything into it
    inline Pt dialJack (Pt card, const std::string& type, int nIns, int nOuts, int k)
    {
        const Pt c = knob (card, type, nIns, nOuts, k); const float r = kDialR * dialScale (type);
        return { c.x - r - 3.0f, c.y - r + 2.0f };
    }

    // the path of a fuse: leaves an output to the right and enters an input from the left; one that has to turn back loops wide
    inline void bezier (Pt a, Pt b, Pt& c1, Pt& c2)
    {
        const float dx = b.x - a.x;
        if (dx < 30.0f)
        {
            const float k = 90.0f + std::abs (dx) * 0.3f, sag = 60.0f + std::abs (dx) * 0.08f;
            c1 = { a.x + k, a.y + sag }; c2 = { b.x - k, b.y + sag };
        }
        else
        {
            const float k = dx * 0.42f, sag = dx < 140.0f ? dx * 0.16f : 22.0f + std::min (dx, 400.0f) * 0.1f;
            c1 = { a.x + k, a.y + sag }; c2 = { b.x - k, b.y + sag };
        }
    }
    inline Pt bezierAt (Pt a, Pt c1, Pt c2, Pt b, float t)
    {
        const float u = 1.0f - t;
        return { u * u * u * a.x + 3 * u * u * t * c1.x + 3 * u * t * t * c2.x + t * t * t * b.x, u * u * u * a.y + 3 * u * u * t * c1.y + 3 * u * t * t * c2.y + t * t * t * b.y };
    }
}
