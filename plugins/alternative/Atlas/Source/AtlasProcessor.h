#pragma once

#include "SkProcessor.h"
#include "AtlasDsp.h"
#include "AtlasRoomShare.h"

struct AtlasTraits
{
    using Dsp  = atl::Dsp;
    using View = atl::Dsp::View;
    static constexpr int kNumParams = atl::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::atlas;
    static constexpr bool hasMemory = false;
    // a session saved before Coupling existed (1.21.0) keeps its sound: without this it would open at the new default
    static void upgradeState (juce::ValueTree& state)
    {
        auto keep = [&state] (const juce::String& id, double value)   // a session from before the parameter keeps its sound
        {
            if (state.getChildWithProperty ("id", id).isValid()) return;
            juce::ValueTree p ("PARAM");
            p.setProperty ("id", id, nullptr); p.setProperty ("value", value, nullptr);
            state.appendChild (p, nullptr);
        };
        keep ("coupling", 0.0);
        keep ("character", 0.0);
        for (int q = 0; q < atl::kPortals; ++q) keep ("portal" + juce::String (q + 1) + "Mat", 0.0);
    }
    static constexpr bool kSanitizeInput = true;   // a non-finite sample is zeroed and the engine starts again from its clean copy (one NaN parameter used to poison it for good)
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

// The shared room is Room 1 of the scene: the mapping (and why) is in AtlasRoomShare.h.
inline void AtlasTraits::roomRead (sk::SkProcessorBase& p, sk::room::RoomData& rd)
{
    atl::roomShareRead (rd, [&p] (int i) { return p.getParam (i); });
}

inline void AtlasTraits::roomApply (sk::SkProcessorBase& p, const sk::room::RoomData& rd)
{
    atl::roomShareApply (rd, [&p] (int i) { return p.getParam (i); }, [&p] (int i, float v) { p.setParamFromUi (i, v); });
}
