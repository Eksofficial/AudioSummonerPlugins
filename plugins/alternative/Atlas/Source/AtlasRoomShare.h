#pragma once

// How Atlas takes part in the live room link (SkRoomLink.h), without JUCE so it can be tested offline (tests/atlas_plugin_test.cpp).
// The shared room is Room 1 of the scene: its size, materials, and where Source 1 and the listener stand inside it. Atlas has one wall material
// and Masonry six surfaces: Atlas takes the west wall, and leaves the other three as they are in the shared room unless its own wall changes.
//
// 1.17.1: reading what you just applied gives back the room you applied. Before, a parameter that had been clamped to Atlas's own range (a 2 m
// room at Size Scale 0.25 is 0.5 m here, held at 2) was published as a different room (8 m) on the next tick, and a Source 1 or a listener
// standing outside Room 1 was dragged to its wall whenever a peer changed anything.

#include "AtlasParams.h"
#include <algorithm>
#include <cmath>

namespace atl
{
    // the value a shared field takes in an Atlas parameter: scaled, then held to the parameter's own range
    inline float roomShareFit (int param, float v) { const auto& p = params()[param]; return std::min (p.hi, std::max (p.lo, v)); }

    // fill the fields Atlas owns from its parameters. get (i) is the parameter's plain value. Room 1 off: nothing to share.
    template <class Get> void roomShareRead (sk::room::RoomData& rd, Get get)
    {
        if (get (pRoom (0, rfOn)) < 0.5f) return;
        const sk::room::RoomData was = rd;   // the shared room as it came in
        const float sz = was.sizeScale > 0.0f ? was.sizeScale : 1.0f;
        const float rx = get (pRoom (0, rfX)), ry = get (pRoom (0, rfY));
        // a field whose parameter is what the shared value would have given (after the parameter's own clamp) keeps the shared value
        auto fromParam = [&] (int param, float origin, float sharedValue) -> float
        {
            const float v = get (param);
            if (std::abs (v - roomShareFit (param, origin + sharedValue * sz)) < 0.02f) return sharedValue;
            return (v - origin) / sz;
        };
        rd.w = fromParam (pRoom (0, rfW), 0.0f, was.w); rd.d = fromParam (pRoom (0, rfD), 0.0f, was.d); rd.h = fromParam (pRoom (0, rfH), 0.0f, was.h);
        const int wall = (int) std::lround (get (pRoom (0, rfWall)));
        if (wall != rd.material[0]) for (int i = 0; i < 4; ++i) rd.material[i] = wall;
        rd.material[4] = (int) std::lround (get (pRoom (0, rfFloor))); rd.material[5] = (int) std::lround (get (pRoom (0, rfCeil)));
        // Source 1 stands where Masonry's Distance has put it (the effective source): if that is where the parameters are, the shared record stays as it is
        float ex, ey, ez; sk::room::effectiveSource (was, ex, ey, ez);
        const bool srcSame = std::abs (get (pSource (0, sfX)) - roomShareFit (pSource (0, sfX), rx + ex * sz)) < 0.02f && std::abs (get (pSource (0, sfY)) - roomShareFit (pSource (0, sfY), ry + ey * sz)) < 0.02f
                          && std::abs (get (pSource (0, sfZ)) - roomShareFit (pSource (0, sfZ), ez * sz)) < 0.02f;
        if (! srcSame) { rd.distScale = 1.0f; rd.srcX = (get (pSource (0, sfX)) - rx) / sz; rd.srcY = (get (pSource (0, sfY)) - ry) / sz; rd.srcZ = get (pSource (0, sfZ)) / sz; }
        rd.lisX = fromParam (pLisX, rx, was.lisX); rd.lisY = fromParam (pLisY, ry, was.lisY); rd.lisZ = fromParam (pLisZ, 0.0f, was.lisZ);
        sk::room::clamp (rd);
    }

    // set the parameters from a shared room. get (i) / set (i, plain value) as above (set clamps to the parameter's range).
    template <class Get, class Set> void roomShareApply (const sk::room::RoomData& rd, Get get, Set setter)
    {
        auto set = [&] (int i, float v) { if (std::abs (get (i) - v) > 0.004f) setter (i, v); };
        const float sz = rd.sizeScale > 0.0f ? rd.sizeScale : 1.0f;
        set (pRoom (0, rfOn), 1.0f);
        set (pRoom (0, rfW), rd.w * sz); set (pRoom (0, rfD), rd.d * sz); set (pRoom (0, rfH), rd.h * sz);
        set (pRoom (0, rfWall), (float) rd.material[0]); set (pRoom (0, rfFloor), (float) rd.material[4]); set (pRoom (0, rfCeil), (float) rd.material[5]);
        const float rx = get (pRoom (0, rfX)), ry = get (pRoom (0, rfY));
        // a position that Atlas would publish as this very value (a source or you standing outside Room 1 reads as its wall) stays where it is
        auto place = [&] (int param, float origin, float shared, float roomSize)
        {
            const float rel = std::min (std::max ((get (param) - origin) / sz, 0.0f), roomSize);
            if (std::abs (rel - shared) < 0.01f) return;
            set (param, origin + shared * sz);
        };
        float sx, sy, sz1; sk::room::effectiveSource (rd, sx, sy, sz1);   // (where Masonry's Distance has moved it)
        place (pSource (0, sfX), rx, sx, rd.w); place (pSource (0, sfY), ry, sy, rd.d); place (pSource (0, sfZ), 0.0f, sz1, rd.h);
        place (pLisX, rx, rd.lisX, rd.w); place (pLisY, ry, rd.lisY, rd.d); place (pLisZ, 0.0f, rd.lisZ, rd.h);
    }
}
