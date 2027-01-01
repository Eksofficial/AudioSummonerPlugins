#pragma once

#include "SkProcessor.h"
#include "ChiselDsp.h"

struct ChiselTraits
{
    using Dsp  = rkn::Multi;
    using View = rkn::Multi::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr sk::lic::Product product = sk::lic::chisel;     // paid, 25 USD
    static constexpr int kNumParams = rkn::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can drive a node's gain, the threshold...
    static constexpr bool kBinaural = true;        // the monitor key: Binaural, Lo/Ro, Lt/Rt, Mono (virtual 7.1 on a stereo track)
    static constexpr bool kLatencyFromParams = true;   // Look-ahead: the host has the right latency from the moment a session loads
    static int latencyFor (const float* p, double sr) { return rkn::Dsp::latencyFor (p, sr); }
    static constexpr int kLinkKeepFirst = rkn::pLook, kLinkKeepLast = rkn::kNumParams - 1;   // Look-ahead changes the latency, the rest are switches: Puppeteer leaves them alone
    static constexpr int kKeepParam = rkn::pKey;   // choosing a preset leaves the sidechain choice
    static constexpr int kCeilingParam = rkn::pCeiling;
    static const sk::ParamInfo* params() { return rkn::kParams; }
    static const std::vector<sk::Preset>& presets() { return rkn::presets(); }
    static const char* presetGroups() { return rkn::presetGroups(); }
    static const char* name() { return "Chisel"; }
    static const char* oldName() { return "Reckoner"; }   // its name until 1.28.0: sessions and user presets saved then still load (SkProcessor.h)
    static double tailSeconds() { return 0.5; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return rkn::help (i); }

    // Make room (1.29.0): this Chisel's id and track name go to the engine, and the tracks it makes room for are kept with the session.
    // "roomWith" is "id|name;id|name" (up to three), "roomName" a name typed for this track (used before the host's).
    static juce::String clean (const juce::String& n) { return n.removeCharacters ("|;").trim().substring (0, 40); }
    static std::vector<rkn::RoomClient::Partner> partnersOf (const juce::String& t)
    {
        std::vector<rkn::RoomClient::Partner> out;
        for (const auto& e : juce::StringArray::fromTokens (t, ";", ""))
            if (const auto id = (uint64_t) e.upToFirstOccurrenceOf ("|", false, false).getHexValue64()) out.push_back ({ id, e.fromFirstOccurrenceOf ("|", false, false).toStdString() });
        return out;
    }
    static juce::String partnerText (const std::vector<rkn::RoomClient::Partner>& p)
    {
        juce::StringArray a; for (const auto& x : p) a.add (juce::String::toHexString ((juce::int64) x.id) + "|" + clean (juce::String (juce::CharPointer_UTF8 (x.name.c_str()))));
        return a.joinIntoString (";");
    }
    static void linkBeat (Dsp& d, juce::AudioProcessorValueTreeState& s, uint64_t id, uint64_t origin, const juce::String& track)
    {
        auto& room = *d.roomClient();
        const auto want = s.state.getProperty ("roomWith").toString();
        if (want != partnerText (room.partners())) room.setPartners (partnersOf (want));
        const auto typed = clean (s.state.getProperty ("roomName").toString());
        room.beat (id, origin, (typed.isNotEmpty() ? typed : clean (track)).toStdString());
        const auto now = partnerText (room.partners());                     // a partner that was renamed, or a copy that found the copy of its partner
        if (now != want) s.state.setProperty ("roomWith", now, nullptr);
    }
};

using ChiselProcessor = sk::SkProcessor<ChiselTraits>;
