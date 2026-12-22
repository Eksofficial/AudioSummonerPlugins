#pragma once

#include "SkProcessor.h"
#include "AtlasDsp.h"

struct AtlasTraits
{
    using Dsp  = atl::Dsp;
    using View = atl::Dsp::View;
    static constexpr int kNumParams = atl::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::atlas;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can open and close a door, move a source or the listener
    static constexpr int kCeilingParam = atl::pCeiling;
    static constexpr bool kRoomLinkDefaultOn = false;   // 2026-12-14 audit: a scene is a whole map; a peer's room would overwrite its Room 1 and Source 1, so Atlas joins only when you click LINK
    static constexpr bool kRoomLink = true;   // the live room link with Masonry and Hollow: Room 1, Source 1 and the listener follow their room
    static void roomRead (sk::SkProcessorBase& p, sk::room::RoomData& rd);
    static void roomApply (sk::SkProcessorBase& p, const sk::room::RoomData& rd);
    static const sk::ParamInfo* params() { return atl::params(); }
    static const std::vector<sk::Preset>& presets() { return atl::presets(); }
    static const char* name() { return "Atlas"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return atl::help (i); }
};

using AtlasProcessor = sk::SkProcessor<AtlasTraits>;

// The shared room is Room 1 of the scene (its size, materials, and where Source 1 and the listener stand inside it). Atlas has one wall material
// and Masonry six surfaces: Atlas takes the west wall, and leaves the other three as they are in the shared room unless its own wall changes.
inline void AtlasTraits::roomRead (sk::SkProcessorBase& p, sk::room::RoomData& rd)
{
    using namespace atl;
    if (p.getParam (pRoom (0, rfOn)) < 0.5f) return;   // no Room 1: nothing to share
    const float sz = rd.sizeScale > 0.0f ? rd.sizeScale : 1.0f;
    const float rx = p.getParam (pRoom (0, rfX)), ry = p.getParam (pRoom (0, rfY));
    rd.w = p.getParam (pRoom (0, rfW)) / sz; rd.d = p.getParam (pRoom (0, rfD)) / sz; rd.h = p.getParam (pRoom (0, rfH)) / sz;
    const int wall = (int) std::lround (p.getParam (pRoom (0, rfWall)));
    if (wall != rd.material[0]) for (int i = 0; i < 4; ++i) rd.material[i] = wall;
    rd.material[4] = (int) std::lround (p.getParam (pRoom (0, rfFloor))); rd.material[5] = (int) std::lround (p.getParam (pRoom (0, rfCeil)));
    rd.distScale = 1.0f;   // Atlas has no Distance: its Source 1 stands where the sound really is
    rd.srcX = (p.getParam (pSource (0, sfX)) - rx) / sz; rd.srcY = (p.getParam (pSource (0, sfY)) - ry) / sz; rd.srcZ = p.getParam (pSource (0, sfZ)) / sz;
    rd.lisX = (p.getParam (pLisX) - rx) / sz; rd.lisY = (p.getParam (pLisY) - ry) / sz; rd.lisZ = p.getParam (pLisZ) / sz;
    sk::room::clamp (rd);
}

inline void AtlasTraits::roomApply (sk::SkProcessorBase& p, const sk::room::RoomData& rd)
{
    using namespace atl;
    auto set = [&p] (int i, float v) { if (std::abs (p.getParam (i) - v) > 0.004f) p.setParamFromUi (i, v); };
    const float sz = rd.sizeScale > 0.0f ? rd.sizeScale : 1.0f;
    set (pRoom (0, rfOn), 1.0f);
    set (pRoom (0, rfW), rd.w * sz); set (pRoom (0, rfD), rd.d * sz); set (pRoom (0, rfH), rd.h * sz);
    set (pRoom (0, rfWall), (float) rd.material[0]); set (pRoom (0, rfFloor), (float) rd.material[4]); set (pRoom (0, rfCeil), (float) rd.material[5]);
    const float rx = p.getParam (pRoom (0, rfX)), ry = p.getParam (pRoom (0, rfY));
    float sx, sy, sz1; sk::room::effectiveSource (rd, sx, sy, sz1);   // (where Masonry's Distance has moved it)
    set (pSource (0, sfX), rx + sx * sz); set (pSource (0, sfY), ry + sy * sz); set (pSource (0, sfZ), sz1 * sz);
    set (pLisX, rx + rd.lisX * sz); set (pLisY, ry + rd.lisY * sz); set (pLisZ, rd.lisZ * sz);
}
