#include "HollowProcessor.h"
#include "HollowEditor.h"
#include "SkRoom.h"
#include "SkRoomPresets.h"
#include <string>
#include <cmath>
#include <algorithm>
#include <vector>

//==============================================================================
// Factory presets. A preset sets the room, the walls and the feature blocks (everything except
// Mix, Output (trim), LFE send, Stereo input and the Headphone preview).
namespace
{
    using hollow::Params;
    using namespace sk::room;

    struct Preset { const char* name; Params p; };

    // the parameters a factory preset sets
    constexpr int presetIdx[] = {
        hp::RoomW, hp::RoomD, hp::RoomH, hp::SrcX, hp::SrcY, hp::SrcZ, hp::LisX, hp::LisY, hp::LisZ, hp::Size, hp::Seed,
        hp::MatW, hp::MatE, hp::MatN, hp::MatS, hp::MatFloor, hp::MatCeil,
        hp::Occupancy, hp::Openness, hp::OpenSpeed, hp::OutsideType, hp::OutsideLevel,
        hp::ChamberOn, hp::ChamberSize, hp::ChamberMat, hp::ChamberDecay, hp::Doorway, hp::ChamberLevel,
        hp::Axis, hp::LowDecay, hp::HighDecay, hp::PreDelay, hp::Onset, hp::TailLevel, hp::SourceRoom,
        hp::Decay, hp::Bright, hp::Endless, hp::Natural, hp::AutoTiming, hp::StereoIn, hp::LfeSend,   // 2026-12-14 audit: a preset no longer leaves these behind
        hp::BassModes   // 1.25.0: some presets turn it on, so every preset sets it
    };
    constexpr int numPresetIdx = (int) (sizeof (presetIdx) / sizeof (presetIdx[0]));

    // every parameter value of a Params, by hp::Idx (only the preset ones are used)
    void valuesOf (const Params& p, float* v)
    {
        v[hp::RoomW] = p.roomW; v[hp::RoomD] = p.roomD; v[hp::RoomH] = p.roomH;
        v[hp::SrcX] = p.srcX; v[hp::SrcY] = p.srcY; v[hp::SrcZ] = p.srcZ;
        v[hp::LisX] = p.lisX; v[hp::LisY] = p.lisY; v[hp::LisZ] = p.lisZ;
        v[hp::Size] = p.sizeScale; v[hp::Seed] = (float) p.seed;
        v[hp::MatW] = (float) p.material[0]; v[hp::MatE] = (float) p.material[1]; v[hp::MatN] = (float) p.material[2];
        v[hp::MatS] = (float) p.material[3]; v[hp::MatFloor] = (float) p.material[4]; v[hp::MatCeil] = (float) p.material[5];
        v[hp::Occupancy] = p.occupancy; v[hp::Openness] = p.openness; v[hp::OpenSpeed] = p.openSpeed;
        v[hp::OutsideType] = (float) p.outsideType; v[hp::OutsideLevel] = p.outsideLevelDb;
        v[hp::ChamberOn] = (float) p.chamberOn; v[hp::ChamberSize] = p.chamberSize; v[hp::ChamberMat] = (float) p.chamberMaterial;
        v[hp::ChamberDecay] = p.chamberDecay; v[hp::Doorway] = p.doorway; v[hp::ChamberLevel] = p.chamberLevelDb;
        v[hp::Axis] = p.axisAmount; v[hp::LowDecay] = p.lowDecayMult; v[hp::HighDecay] = p.highDecayMult;
        v[hp::SourceRoom] = (float) p.sourceChamber;
        v[hp::Decay] = p.decayMult; v[hp::Bright] = p.brightness; v[hp::Endless] = p.endless;
        v[hp::Natural] = (float) p.natural; v[hp::AutoTiming] = (float) p.autoTiming; v[hp::StereoIn] = (float) p.stereoIn; v[hp::LfeSend] = p.lfeSend;
        v[hp::PreDelay] = p.preDelayMs; v[hp::Onset] = p.onsetMs; v[hp::TailLevel] = p.tailLevelDb;
        v[hp::BassModes] = p.bassModes * 100.0f;
    }

    const std::vector<Preset>& ownPresets()
    {
        static const std::vector<Preset> list = []
        {
            std::vector<Preset> L;
            // name, W D H (m), walls W E N S Floor Ceiling, seed, pre-delay, onset, axis amount
            auto room = [&L] (const char* name, float w, float d, float h,
                              int mW, int mE, int mN, int mS, int mF, int mC,
                              int seed, float pre, float onset, float axis) -> Params&
            {
                Params p;
                p.roomW = w; p.roomD = d; p.roomH = h;
                p.srcX = w * 0.5f; p.srcY = d * 0.33f; p.srcZ = std::min (1.6f, h);
                p.lisX = w * 0.5f; p.lisY = d * 0.66f; p.lisZ = std::min (1.6f, h);
                p.material[0] = mW; p.material[1] = mE; p.material[2] = mN; p.material[3] = mS; p.material[4] = mF; p.material[5] = mC;
                p.seed = seed; p.preDelayMs = pre; p.onsetMs = onset; p.axisAmount = axis;
                L.push_back ({ name, p });
                return L.back().p;
            };

            room ("Tavern", 9.0f, 7.0f, 3.0f, MatWood, MatWood, MatPlaster, MatTapestry, MatWood, MatWood, 9, 6.f, 20.f, 0.3f)
                .occupancy = 0.4f;
            room ("Stone Hall", 16.0f, 30.0f, 10.0f, MatStone, MatStone, MatStone, MatStone, MatFlagstone, MatStone, 3, 18.f, 60.f, 0.5f);
            {
                auto& p = room ("Cathedral", 24.0f, 60.0f, 25.0f, MatStone, MatStone, MatStone, MatStone, MatFlagstone, MatVaultedStone, 5, 30.f, 90.f, 0.6f);
                p.highDecayMult = 0.8f;
            }
            {
                auto& p = room ("Crypt", 6.0f, 10.0f, 3.0f, MatVaultedStone, MatVaultedStone, MatVaultedStone, MatVaultedStone, MatFlagstone, MatVaultedStone, 7, 6.f, 30.f, 0.4f);
                p.lowDecayMult = 1.2f;
            }
            room ("Cellar", 5.0f, 6.0f, 2.4f, MatStone, MatStone, MatStone, MatStone, MatEarth, MatWood, 13, 4.f, 15.f, 0.3f);
            {
                auto& p = room ("Cave", 20.0f, 35.0f, 12.0f, MatStone, MatStone, MatStone, MatStone, MatEarth, MatStone, 21, 20.f, 80.f, 0.4f);
                p.lowDecayMult = 1.2f; p.highDecayMult = 0.7f;
            }
            room ("Wooden Hut", 5.0f, 4.0f, 2.6f, MatWood, MatWood, MatWood, MatWood, MatWood, MatWood, 2, 2.f, 10.f, 0.2f);
            room ("Corridor", 3.0f, 22.0f, 3.5f, MatStone, MatStone, MatStone, MatStone, MatFlagstone, MatVaultedStone, 11, 5.f, 20.f, 1.0f);
            room ("Tower", 5.0f, 5.0f, 24.0f, MatStone, MatStone, MatStone, MatStone, MatFlagstone, MatStone, 4, 10.f, 40.f, 0.9f);
            {
                auto& p = room ("Hall with Chapel", 16.0f, 28.0f, 10.0f, MatStone, MatStone, MatStone, MatStone, MatFlagstone, MatStone, 3, 18.f, 60.f, 0.5f);
                p.chamberOn = 1; p.chamberSize = 0.25f; p.chamberMaterial = MatVaultedStone; p.chamberDecay = 1.3f;
                p.doorway = 0.4f; p.chamberLevelDb = -8.f;
            }
            {
                auto& p = room ("Cave with Back Chamber", 20.0f, 35.0f, 12.0f, MatStone, MatStone, MatStone, MatStone, MatEarth, MatStone, 21, 20.f, 80.f, 0.4f);
                p.lowDecayMult = 1.2f; p.highDecayMult = 0.7f;
                p.chamberOn = 1; p.chamberSize = 3.0f; p.chamberMaterial = MatStone; p.chamberDecay = 2.0f;
                p.doorway = 0.3f; p.chamberLevelDb = -4.f;
            }
            {
                auto& p = room ("Door Ajar", 10.0f, 8.0f, 3.5f, MatPlaster, MatPlaster, MatStone, MatPlaster, MatFlagstone, MatWood, 6, 8.f, 30.f, 0.3f);
                p.openness = 0.3f; p.openSpeed = 0.5f; p.outsideType = hollow::OutsideCourtyard; p.outsideLevelDb = 0.f;
            }
            room ("Full Tavern", 9.0f, 7.0f, 3.0f, MatWood, MatWood, MatPlaster, MatTapestry, MatWood, MatWood, 9, 6.f, 20.f, 0.3f)
                .occupancy = 0.8f;
            room ("Empty Tavern", 9.0f, 7.0f, 3.0f, MatWood, MatWood, MatPlaster, MatTapestry, MatWood, MatWood, 9, 6.f, 20.f, 0.3f)
                .occupancy = 0.0f;
            // ---- 1.2: more rooms, openings with echoes, sound from the coupled room
            {
                auto& p = room ("Chapel Behind the Door", 16.0f, 28.0f, 10.0f, MatStone, MatStone, MatStone, MatStone, MatFlagstone, MatStone, 3, 18.f, 60.f, 0.5f);
                p.chamberOn = 1; p.sourceChamber = 1; p.chamberSize = 0.25f; p.chamberMaterial = MatVaultedStone; p.chamberDecay = 1.3f; p.doorway = 0.3f; p.chamberLevelDb = -10.f;
            }
            {
                auto& p = room ("Party Next Door", 9.0f, 7.0f, 3.0f, MatPlaster, MatPlaster, MatPlaster, MatPlaster, MatCarpet, MatPlaster, 9, 6.f, 20.f, 0.3f);
                p.chamberOn = 1; p.sourceChamber = 1; p.chamberSize = 1.5f; p.chamberMaterial = MatWood; p.chamberDecay = 1.0f; p.doorway = 0.2f; p.chamberLevelDb = -14.f; p.occupancy = 0.3f;
            }
            {
                auto& p = room ("Open Doors, Courtyard", 10.0f, 8.0f, 3.5f, MatPlaster, MatPlaster, MatStone, MatPlaster, MatFlagstone, MatWood, 6, 8.f, 30.f, 0.3f);
                p.openness = 0.6f; p.openSpeed = 0.5f; p.outsideType = hollow::OutsideCourtyard; p.outsideLevelDb = 2.f;
            }
            {
                auto& p = room ("Window on the Canyon", 8.0f, 6.0f, 3.0f, MatStone, MatStone, MatStone, MatStone, MatFlagstone, MatWood, 12, 6.f, 25.f, 0.3f);
                p.openness = 0.5f; p.outsideType = hollow::OutsideCanyon; p.outsideLevelDb = 3.f;
            }
            {
                auto& p = room ("Forest Cabin", 5.0f, 4.0f, 2.6f, MatWood, MatWood, MatWood, MatWood, MatWood, MatWood, 2, 2.f, 10.f, 0.2f);
                p.openness = 0.4f; p.outsideType = hollow::OutsideForest; p.outsideLevelDb = 0.f;
            }
            room ("Stone Stairwell", 3.5f, 3.5f, 14.0f, MatStone, MatStone, MatStone, MatStone, MatFlagstone, MatStone, 8, 5.f, 25.f, 0.9f);
            room ("Library", 14.0f, 10.0f, 5.0f, MatWood, MatWood, MatWood, MatPlaster, MatCarpet, MatWood, 15, 8.f, 30.f, 0.3f).occupancy = 0.2f;
            room ("Dungeon Cell", 3.0f, 3.0f, 2.5f, MatStone, MatStone, MatStone, MatMetal, MatEarth, MatStone, 17, 3.f, 12.f, 0.2f);
            {
                auto& p = room ("Throne Room", 20.0f, 34.0f, 12.0f, MatStone, MatStone, MatTapestry, MatStone, MatFlagstone, MatVaultedStone, 19, 22.f, 70.f, 0.6f);
                p.highDecayMult = 0.85f; p.occupancy = 0.15f;
            }
            room ("Ship's Hold", 8.0f, 26.0f, 4.0f, MatWood, MatWood, MatWood, MatWood, MatWood, MatWood, 23, 6.f, 25.f, 0.8f);
            room ("Bathhouse", 12.0f, 14.0f, 6.0f, MatFlagstone, MatFlagstone, MatStone, MatStone, MatWater, MatVaultedStone, 27, 12.f, 45.f, 0.4f);
            // ---- 1.6: ten more rooms
            room ("Blacksmith Forge", 7.0f, 6.0f, 3.5f, MatStone, MatStone, MatStone, MatWood, MatFlagstone, MatWood, 31, 4.f, 18.f, 0.3f).occupancy = 0.1f;
            room ("Inn Common Room", 11.0f, 8.0f, 3.2f, MatWood, MatWood, MatPlaster, MatPlaster, MatWood, MatWood, 33, 6.f, 22.f, 0.3f).occupancy = 0.5f;
            {
                auto& p = room ("Wizard's Study", 6.0f, 5.0f, 3.0f, MatWood, MatWood, MatTapestry, MatWood, MatCarpet, MatPlaster, 35, 3.f, 14.f, 0.2f);
                p.occupancy = 0.1f;
            }
            {
                auto& p = room ("Great Hall Feast", 14.0f, 30.0f, 9.0f, MatStone, MatStone, MatTapestry, MatStone, MatFlagstone, MatWood, 37, 16.f, 50.f, 0.5f);
                p.occupancy = 0.85f; p.highDecayMult = 0.9f;
            }
            room ("Wine Cellar", 4.0f, 12.0f, 2.6f, MatStone, MatStone, MatStone, MatWood, MatEarth, MatVaultedStone, 39, 4.f, 20.f, 0.8f);
            room ("Armoury", 10.0f, 8.0f, 4.0f, MatStone, MatStone, MatMetal, MatStone, MatFlagstone, MatWood, 41, 8.f, 28.f, 0.3f);
            room ("Prison Corridor", 2.5f, 28.0f, 3.0f, MatStone, MatStone, MatStone, MatStone, MatEarth, MatVaultedStone, 43, 5.f, 18.f, 1.0f);
            {
                auto& p = room ("Sunken Temple", 18.0f, 24.0f, 9.0f, MatVaultedStone, MatVaultedStone, MatStone, MatStone, MatWater, MatVaultedStone, 45, 20.f, 70.f, 0.5f);
                p.lowDecayMult = 1.1f; p.highDecayMult = 0.8f;
            }
            {
                auto& p = room ("Watchtower Top", 5.0f, 5.0f, 3.0f, MatStone, MatStone, MatStone, MatStone, MatStone, MatWood, 47, 2.f, 10.f, 0.3f);
                p.openness = 0.8f; p.openSpeed = 0.4f; p.outsideType = hollow::OutsideCanyon; p.outsideLevelDb = 2.f;
            }
            {
                auto& p = room ("Hay Barn", 12.0f, 20.0f, 7.0f, MatWood, MatWood, MatWood, MatWood, MatEarth, MatWood, 49, 10.f, 35.f, 0.4f);
                p.openness = 0.2f; p.outsideType = hollow::OutsideForest; p.outsideLevelDb = -3.f; p.occupancy = 0.15f;
            }
            // 1.24.0: Masonry's slapbacks and moving sources as Hollow can give them (the tail of the same place)
            {
                auto& p = room ("Canyon Slap", 36.0f, 60.0f, 20.0f, MatStone, MatStone, MatStone, MatOpenAir, MatEarth, MatOpenAir, 1, 90.f, 80.f, 0.3f);
                p.openness = 1.0f; p.outsideType = hollow::OutsideCanyon; p.outsideLevelDb = 4.f;
            }
            {
                auto& p = room ("Castle Slap", 30.6f, 51.0f, 17.85f, MatStone, MatStone, MatStone, MatOpenAir, MatEarth, MatOpenAir, 1, 60.f, 60.f, 0.3f);
                p.openness = 1.0f; p.outsideType = hollow::OutsideCourtyard; p.outsideLevelDb = 3.f;
            }
            {
                auto& p = room ("Street Slap", 18.6f, 31.0f, 10.85f, MatStone, MatStone, MatStone, MatOpenAir, MatEarth, MatOpenAir, 1, 40.f, 40.f, 0.3f);
                p.openness = 1.0f; p.outsideType = hollow::OutsideCourtyard; p.outsideLevelDb = 0.f;
            }
            room ("Moving Footsteps", 14.0f, 12.0f, 4.5f, MatStone, MatStone, MatPlaster, MatStone, MatFlagstone, MatWood, 6, 8.f, 30.f, 0.3f);
            room ("Flyby", 24.0f, 16.0f, 8.0f, MatStone, MatStone, MatStone, MatStone, MatFlagstone, MatOpenAir, 8, 10.f, 40.f, 0.3f);
            { Params d; d.autoTiming = 1; L.push_back ({ "Default Room", d }); }   // (the Auto Timing switch is on in a new instance)   // 1.18.0: what a new instance opens as (it opened as "Tavern *" over this room)
            return L;
        }();
        return list;
    }

    // 1.12.0: the rooms Hollow and Masonry share (SkRoomPresets.h) come first, in the same order and with the same names in both plugins; a room
    // Hollow already had keeps its own tail, one it did not have gets a default one; size, walls, seed and places are the shared table's (1.22.0). Hollow's own extras (the coupled chambers and
    // the openings) follow.
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> list = []
        {
            const auto& own = ownPresets();
            std::vector<Preset> out; std::vector<bool> used (own.size(), false);
            for (const auto& rp : sk::room::roomPresets())
            {
                bool found = false;
                for (size_t i = 0; i < own.size(); ++i)
                    if (! used[i] && std::string (own[i].name) == rp.name) { out.push_back (own[i]); sk::room::setPresetRoom (out.back().p, rp); used[i] = true; found = true; break; }
                if (found) continue;
                Params p;
                sk::room::setPresetRoom (p, rp);
                p.preDelayMs = rp.preDelayMs; p.onsetMs = rp.onsetMs; p.axisAmount = rp.axis;
                out.push_back ({ rp.name, p });
            }
            for (size_t i = 0; i < own.size(); ++i) if (! used[i]) out.push_back (own[i]);
            for (const auto& mr : sk::room::modeRooms())   // 1.25.0: last, after "Default Room"
            {
                Params p;
                sk::room::setPresetRoom (p, mr.room);
                p.preDelayMs = mr.room.preDelayMs; p.onsetMs = mr.room.onsetMs; p.axisAmount = mr.room.axis; p.bassModes = mr.bassModes;
                out.push_back ({ mr.room.name, p });
            }

            // 1.16.0: the old rooms use more of the settings. What a room is full of, and what its surfaces do to the lows and the highs beyond the
            // materials' own numbers (books, hay, earth and hangings soak up highs; bare stone and metal ring brighter; wet tile rings bright).
            // Only a value still at its default is set, so a room that already had its own numbers keeps them. First guesses, not heard.
            struct Colour { const char* name; float low, high, occupancy; };
            static const Colour colours[] = {
                { "Tavern", 0.9f, 0.9f, -1 },            { "Stone Hall", 1.0f, 0.9f, 0.4f },    { "Crypt", -1, 0.85f, 0.4f },
                { "Cellar", 1.0f, 0.85f, -1 },           { "Wooden Hut", 0.9f, 0.9f, -1 },        { "Corridor", 1.0f, 0.95f, -1 },
                { "Tower", 1.1f, 1.0f, -1 },             { "Stone Stairwell", 1.0f, 0.9f, -1 },  { "Library", 0.85f, 0.8f, -1 },
                { "Dungeon Cell", 1.15f, 0.85f, -1 },    { "Ship's Hold", 0.9f, 0.8f, 0.05f },    { "Bathhouse", 0.9f, 1.15f, 0.05f },
                { "Blacksmith Forge", 1.0f, 0.9f, -1 },  { "Wizard's Study", 0.85f, 0.8f, -1 },   { "Wine Cellar", 1.1f, 0.8f, -1 },
                { "Armoury", 1.0f, 1.1f, 0.05f },        { "Prison Corridor", 1.1f, 0.9f, -1 },   { "Hay Barn", 0.9f, 0.75f, -1 },
                { "Courtyard", 1.0f, 1.0f, 0.05f },      { "Cave Mouth", 1.0f, 0.8f, -1 },        { "Glass Atrium", 0.9f, 1.2f, 0.05f },
                { "Chapel", 1.1f, 0.9f, 0.6f },          { "Padded Booth", 0.8f, 0.6f, -1 },      { "Warehouse", 1.1f, 1.1f, 0.35f },
                { "Marble Bath", 0.9f, 1.2f, -1 },       { "Door Ajar", 1.0f, 0.95f, 0.1f },      { "Open Doors, Courtyard", 1.0f, 0.95f, 0.1f },
                { "Window on the Canyon", 1.0f, 0.95f, -1 }, { "Forest Cabin", 0.9f, 0.85f, -1 }, { "Chapel Behind the Door", 1.0f, 0.9f, 0.05f },
                { "Party Next Door", 0.9f, 0.9f, -1 },   { "Watchtower Top", 1.0f, 1.05f, -1 }
            };
            for (auto& pr : out)
                for (const auto& c : colours)
                    if (std::string (pr.name) == c.name)
                    {
                        if (pr.p.lowDecayMult == 1.0f && c.low > 0.0f) pr.p.lowDecayMult = c.low;
                        if (pr.p.highDecayMult == 1.0f && c.high > 0.0f) pr.p.highDecayMult = c.high;
                        if (pr.p.occupancy == 0.0f && c.occupancy > 0.0f) pr.p.occupancy = c.occupancy;
                    }
            return out;
        }();
        return list;
    }

    int defaultPreset()   // what a new instance opens as
    {
        for (size_t i = 0; i < presets().size(); ++i) if (std::string (presets()[i].name) == "Default Room") return (int) i;
        return 0;
    }

    constexpr float presetEps = 0.0005f;
}

int HollowAudioProcessor::presetCount() { return (int) presets().size(); }
int HollowAudioProcessor::getNumPrograms() { return presetCount(); }

juce::String HollowAudioProcessor::presetName (int index)
{
    return juce::isPositiveAndBelow (index, presetCount()) ? juce::String (presets()[(size_t) index].name) : juce::String();
}

void HollowAudioProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, presetCount()))
        return;
    float v[hp::Count] = {};
    valuesOf (presets()[(size_t) index].p, v);
    setLinkDistance (1.0f);
    for (int i = 0; i < numPresetIdx; ++i)
        if (auto* p = param (presetIdx[i]))
            p->setValueNotifyingHost (p->convertTo0to1 (v[presetIdx[i]]));
    currentPreset.store (index);
    apvts.state.setProperty ("preset", index, nullptr);
    editorState.userPreset.clear();
}

bool HollowAudioProcessor::presetIsEdited() const
{
    const int idx = juce::jlimit (0, presetCount() - 1, currentPreset.load());
    float v[hp::Count] = {};
    valuesOf (presets()[(size_t) idx].p, v);
    for (int i = 0; i < numPresetIdx; ++i)
    {
        const float x = v[presetIdx[i]];
        if (std::abs (raw (presetIdx[i]) - x) > presetEps * std::max (1.0f, std::abs (x)))
            return true;
    }
    return false;
}

sk::extra::ParamSet HollowAudioProcessor::presetParams()
{
    juce::StringArray ids;
    for (int i = 0; i < numPresetIdx; ++i) ids.add (hp::ids[presetIdx[i]]);
    ids.add (hp::ids[hp::Trim]);
    return { apvts, ids, { { hp::ids[hp::BassModes], 0.0f } } };   // a preset saved before Bass Modes was part of presets has it off
}

sk::extra::ParamSet HollowAudioProcessor::undoParams()
{
    juce::StringArray ids;
    for (int i = 0; i < hp::Count; ++i)
        if (i != hp::Preview) ids.add (hp::ids[i]);
    return { apvts, ids };
}

//==============================================================================
juce::String HollowAudioProcessor::paramHelp (const juce::String& id) const
{
    static const juce::String materials =
        "Materials: Stone (hard, rings for a long time). Wood (warmer, soaks up the lows). Plaster (smooth, slightly dull). "
        "Tapestry (soft: absorbs most of the mids and highs, a short tail). Glass (bright, a little hollow in the lows). Flagstone (hard floor, a touch darker than stone). "
        "Vaulted stone (the longest, smoothest ring). Open air (absorbs everything: nothing comes back from that surface). "
        "Carpet (soaks up the mids and highs). Metal (very long and bright). "
        "Earth (soft ground, dark and short). Water (a long, bright ring, almost like stone).";

    if (id == "roomW")       return "Room width, west to east, in metres. Wider and longer rooms ring for longer.";
    if (id == "roomD")       return "Room depth, north to south, in metres. You face north (up on the sketch).";
    if (id == "roomH")       return "Room height in metres. A tall room rings slowly between the floor and the ceiling.";
    if (id == "srcX" || id == "srcY" || id == "srcZ") return "Where the sound is, in metres (drag S in the top view). Natural Level and Auto Timing use the distance to the Listener; the room can also be shared with Masonry.";
    if (id == "lisX" || id == "lisY" || id == "lisZ") return "Where you listen, in metres (drag L in the top view). Natural Level and Auto Timing use the distance to the Source; the room can also be shared with Masonry.";
    if (id == "sizeScale")   return "Scales the whole room: 1 is as set, 2 is a room twice as large (a longer, slower tail), 0.5 is half the size.";
    if (id == "seed")        return "Picks the random layout of the tail. The same number always sounds the same. Change it if the tail has a ring or flutter you do not like.";
    if (id == "matW")        return "Material of the west wall (left of the sketch). " + materials;
    if (id == "matE")        return "Material of the east wall (right of the sketch). " + materials;
    if (id == "matN")        return "Material of the north wall (top of the sketch, in front of you). " + materials;
    if (id == "matS")        return "Material of the south wall (bottom of the sketch, behind you). " + materials;
    if (id == "matFloor")    return "Material of the floor. " + materials;
    if (id == "matCeil")     return "Material of the ceiling. " + materials;
    if (id == "occupancy")   return "OCCUPANCY: people and furniture in the room. They soak up the mids and highs more than the lows, so a full room sounds shorter and duller. 0 is an empty room, 1 is packed.";
    if (id == "openness")    return "OPENINGS: how far the doors and windows are open, up to a third of each wall. Open walls let the sound out, so the tail gets shorter and drier, and the outside is heard faintly through them. Moves smoothly at the open speed, so you can automate a door opening.";
    if (id == "openSpeed")   return "Time the openings take to go from fully closed to fully open (and back), in seconds.";
    if (id == "outsideType") return "What is outside the openings. Courtyard: a medium, bright slap. Canyon: a long, late tail. Forest: short and dark, soaked up. Open air: a thin, faint wash.";
    if (id == "outsideLevelDb") return "Level of the outside sound heard through the openings, in dB. It grows with the openness. At the bottom it is off.";
    if (id == "chamberOn")   return "COUPLED ROOM: adds a second room joined to the first through a doorway, like a chapel off a hall or a cave behind a cave. Sound leaks from one into the other, so the decay has two slopes: a fast one, then a slow one.";
    if (id == "chamberSize") return "Volume of the second room against the main room (same shape). 0.25 is a small side room, 4 is a huge space behind.";
    if (id == "chamberMaterial") return "Material of every surface of the second room. " + materials;
    if (id == "chamberDecay") return "Makes the second room ring longer (above 1) or shorter (below 1) than its materials say.";
    if (id == "sourceRoom")  return "SOUND IN THE COUPLED ROOM: the sound is made in the second room and you listen from the main room. You hear it through the doorway: muffled and late, as if behind a door. Needs the coupled room on.";
    if (id == "doorway")     return "How wide the doorway between the two rooms is. 0 is a closed wall (the rooms do not talk to each other), 1 is a wide arch.";
    if (id == "chamberLevelDb") return "How loudly the second room is heard directly, in dB. At the bottom you only hear it through the main room.";
    if (id == "axisAmount")  return "ANISOTROPY: how much the room's shape matters. 0 is a perfectly even, diffuse room. Higher, each direction rings on its own: a long corridor rings front and back, a wide room rings left and right, a tall tower rings high and low. The X, Y, Z numbers show the share of each direction.";
    if (id == "lowDecayMult") return "Makes the lows (below 350 Hz) ring longer (above 1) or shorter (below 1) than the walls say.";
    if (id == "highDecayMult") return "Makes the highs (above 2.8 kHz) ring longer (above 1) or shorter (below 1) than the walls say.";
    if (id == "decayMult")   return "DECAY: makes the whole tail ring longer (above 1) or shorter (below 1) than the room and its walls say, like turning a reverb's decay dial. 1 is the physical room.";
    if (id == "brightness")  return "BRIGHTNESS: darker to the left (the highs die sooner, the lows ring on), brighter to the right (the highs ring, the lows die sooner). 0 is what the walls say.";
    if (id == "endless")     return "ENDLESS: stretches every decay up to six times and lets it ring for up to two minutes. For a hall that never really ends. 0 is off.";
    if (id == "preDelayMs")  return "Time before the tail starts, in ms. A longer pre-delay keeps the dry sound clear of the tail.";
    if (id == "onsetMs")     return "How long the tail takes to build up after the pre-delay, in ms. 0 starts at once; a long onset swells in.";
    if (id == "autoTiming")  return "Auto Timing: the pre-delay follows how much longer the first echo takes than the direct sound (from the Source and Listener positions), and the onset follows the size of the room (the tail builds up when the echoes get dense: later in a big room). The Pre-delay and Onset dials then scale that (10 ms and 40 ms are times 1). Off: the dials are the times.";
    if (id == "natural")     return "Natural Level: the tail sits where a real room of this size and absorption puts it for the distance between Source and Listener (the direct sound falls with distance, the reverberant field does not, so a far source is wetter). The room's critical distance, where the two are equal, is shown in the readout. Off: the tail is at the Tail dial and ignores distance.";
    if (id == "stereoIn")    return "Off: left and right are mixed into one source feeding the tail. On: left and right feed different parts of the tail, which keeps a wide stereo image.";
    if (id == "tailLevelDb") return "Level of the tail (the main room and the second room together), in dB. At the bottom it is off.";
    if (id == "lfeSend")     return "Share of the low end of the tail sent to the LFE channel. 0 keeps the LFE silent.";
    if (id == "trimDb")      return "Overall output level (dry and tail together).";
    if (id == "mix")         return "Balance between the dry sound and the tail. At 50% both are at their natural level; above, the dry sound fades out; 100% is the tail only (for a send).";
    if (id == "character")   return "MATERIAL CHARACTER: how far apart the materials sound. At 0% they behave as measured, where stone, metal and vaulted stone differ very little. At 100% they behave as a game would have them: stone long, wood warm, glass thin and bright, metal ringing, cloth and carpet dead, earth muffled.";
    if (id == "bassModes")   return "BASS MODES: the room rings at its own low frequencies, as a real box room does below about 200 Hz. Which notes boom follows the room's size; how strongly follows where the source and the listener stand; how long follows the surfaces. 100% is the level of the room, 0% is off. A large hall has few or none. With Masonry and Hollow on the same track, turn it on in one of them only.";
    if (id == "afterMasonry") return "After Masonry: turn it on when Hollow comes after Masonry on the same track. The tail is then also fed by Masonry's reflections, which makes it several dB too loud (more in hard rooms and at a distance); this turns the feed down by just that much, worked out from the room, for Masonry at Mix 50% and Reflect 100%. Link the two, and it also follows Masonry's Room Level. Leave it off when the two are on parallel sends.";
    if (id == "stereoTrack") return "What a stereo track gets. Headphones: the dry sound is untouched and the tail goes round your head. Speakers: the dry sound is untouched and the surround channels are folded into left and right. Headphones, dry too: the way it was before (the dry sound passes the headphone model as well, about 6 dB quieter), kept for older sessions. No effect on a surround track.";
    if (id == "feedAll")     return "Off: the room hears the front left and right of a surround track. On: it hears the centre and the surrounds too (3 dB down, never the LFE). Either way the other channels stay in the track as dry sound.";
    if (id == "preview")     return "Hear the surround result on headphones: all the speakers are rendered binaurally to outputs 1 and 2. For checking only, turn it off to render.";
    return {};
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout HollowAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addF = [&layout] (int idx, const juce::String& name, float lo, float hi, float step, float def,
                           const juce::String& unit, float centre = 0.0f)
    {
        juce::NormalisableRange<float> r (lo, hi, step);
        if (centre > lo && centre < hi) r.setSkewForCentre (centre);
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { hp::ids[idx], 1 }, name, r, def,
            juce::AudioParameterFloatAttributes().withLabel (unit)));
    };
    auto addB = [&layout] (int idx, const juce::String& name, bool def)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { hp::ids[idx], 1 }, name, def));
    };
    auto addI = [&layout] (int idx, const juce::String& name, int lo, int hi, int def)
    {
        layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { hp::ids[idx], 1 }, name, lo, hi, def));
    };
    auto addC = [&layout] (int idx, const juce::String& name, const juce::StringArray& choices, int def)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { hp::ids[idx], 1 }, name, choices, def));
    };

    juce::StringArray mats;
    for (int i = 0; i < hollow::Engine::numMaterials(); ++i) mats.add (hollow::Engine::materialName (i));
    juce::StringArray outside;
    for (int i = 0; i < hollow::Engine::numOutsideTypes(); ++i) outside.add (hollow::Engine::outsideTypeName (i));

    const hollow::Params d;   // defaults from the engine header

    addF (hp::RoomW, "Room Width",  2.0f, 60.0f, 0.01f, d.roomW, "m", 12.0f);
    addF (hp::RoomD, "Room Depth",  2.0f, 60.0f, 0.01f, d.roomD, "m", 12.0f);
    addF (hp::RoomH, "Room Height", 2.0f, 30.0f, 0.01f, d.roomH, "m", 6.0f);
    addF (hp::SrcX, "Source X", 0.0f, 60.0f, 0.01f, d.srcX, "m");
    addF (hp::SrcY, "Source Y", 0.0f, 60.0f, 0.01f, d.srcY, "m");
    addF (hp::SrcZ, "Source Z", 0.0f, 30.0f, 0.01f, d.srcZ, "m");
    addF (hp::LisX, "Listener X", 0.0f, 60.0f, 0.01f, d.lisX, "m");
    addF (hp::LisY, "Listener Y", 0.0f, 60.0f, 0.01f, d.lisY, "m");
    addF (hp::LisZ, "Listener Z", 0.0f, 30.0f, 0.01f, d.lisZ, "m");
    addF (hp::Size, "Size", 0.25f, 4.0f, 0.01f, d.sizeScale, "x", 1.0f);
    addI (hp::Seed, "Seed", 0, 999, d.seed);

    addC (hp::MatW,     "Material West",    mats, d.material[0]);
    addC (hp::MatE,     "Material East",    mats, d.material[1]);
    addC (hp::MatN,     "Material North",   mats, d.material[2]);
    addC (hp::MatS,     "Material South",   mats, d.material[3]);
    addC (hp::MatFloor, "Material Floor",   mats, d.material[4]);
    addC (hp::MatCeil,  "Material Ceiling", mats, d.material[5]);

    addF (hp::Occupancy, "Occupancy", 0.0f, 1.0f, 0.01f, d.occupancy, "");
    addF (hp::Openness,  "Openness",  0.0f, 1.0f, 0.01f, d.openness, "");
    addF (hp::OpenSpeed, "Open Speed", 0.05f, 5.0f, 0.01f, d.openSpeed, "s", 0.5f);
    addC (hp::OutsideType, "Outside Type", outside, d.outsideType);
    addF (hp::OutsideLevel, "Outside Level", -60.0f, 12.0f, 0.1f, d.outsideLevelDb, "dB");

    addB (hp::ChamberOn, "Chamber", d.chamberOn != 0);
    addF (hp::ChamberSize, "Chamber Size", 0.05f, 4.0f, 0.01f, d.chamberSize, "x", 1.0f);
    addC (hp::ChamberMat, "Chamber Material", mats, d.chamberMaterial);
    addF (hp::ChamberDecay, "Chamber Decay", 0.25f, 4.0f, 0.01f, d.chamberDecay, "x", 1.0f);
    addF (hp::Doorway, "Doorway", 0.0f, 1.0f, 0.01f, d.doorway, "");
    addF (hp::ChamberLevel, "Chamber Level", -60.0f, 12.0f, 0.1f, d.chamberLevelDb, "dB");

    addF (hp::Axis, "Axis Amount", 0.0f, 1.0f, 0.01f, d.axisAmount, "");
    addF (hp::LowDecay, "Low Decay", 0.25f, 4.0f, 0.01f, d.lowDecayMult, "x", 1.0f);
    addF (hp::HighDecay, "High Decay", 0.25f, 4.0f, 0.01f, d.highDecayMult, "x", 1.0f);
    addF (hp::Decay, "Decay", 0.25f, 4.0f, 0.01f, d.decayMult, "x", 1.0f);
    addF (hp::Bright, "Brightness", -100.0f, 100.0f, 1.0f, d.brightness, "");
    addF (hp::Endless, "Endless", 0.0f, 1.0f, 0.01f, d.endless, "");
    addF (hp::PreDelay, "Pre-delay", 0.0f, 500.0f, 0.1f, d.preDelayMs, "ms", 60.0f);
    addF (hp::Onset, "Onset", 0.0f, 300.0f, 0.1f, d.onsetMs, "ms", 60.0f);
    addB (hp::StereoIn, "Stereo Input", d.stereoIn != 0);
    addB (hp::Natural, "Natural Level", false);
    addB (hp::AutoTiming, "Auto Timing", true);

    addF (hp::TailLevel, "Tail Level", -60.0f, 12.0f, 0.1f, d.tailLevelDb, "dB");
    addF (hp::LfeSend, "LFE Send", 0.0f, 1.0f, 0.01f, d.lfeSend, "");
    addF (hp::Trim, "Output", -24.0f, 12.0f, 0.1f, 0.0f, "dB");

    addF (hp::Mix, "Mix", 0.0f, 100.0f, 1.0f, 35.0f, "%");
    addB (hp::Preview, "Headphone Preview", false);
    addC (hp::StereoWet, "Stereo Track", { "Headphones, dry too", "Headphones", "Speakers" }, 1);
    addB (hp::FeedAll, "Hear All Channels", false);
    addF (hp::BassModes, "Bass Modes", 0.0f, 200.0f, 1.0f, 0.0f, "%");
    addF (hp::Character, "Material Character", 0.0f, 100.0f, 1.0f, 100.0f, "%");
    addB (hp::AfterMasonry, "After Masonry", false);
    addB (hp::SourceRoom, "Sound In Coupled Room", false);

    return layout;
}

//==============================================================================
HollowAudioProcessor::HollowAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::discreteChannels (8), true)),
      apvts (*this, nullptr, "Hollow", createParameterLayout()),
      engine (std::make_unique<hollow::Engine>())
{
    for (int i = 0; i < hp::Count; ++i)
        pv[(size_t) i] = apvts.getRawParameterValue (hp::ids[i]);
    currentPreset.store (defaultPreset());   // "Default Room": a new instance is that room (a saved state sets its own)

    // a valid View for an editor opened before the first prepareToPlay (like Masonry)
    engine->setParams (readParams());
    engine->prepare (44100.0, chunk);

    // the live room link: Hollow owns everything in the room, occupancy and openings included
    roomSide = std::make_unique<sk::roomlink::Side> (apvts.state,
        [this] (sk::room::RoomData& rd) { currentRoom (rd); },
        [this] (const sk::room::RoomData& rd) { applyRoom (rd, true); });
    setMasonryLevel (sk::room::kLevelLower);   // a new instance: a new Masonry (a session from before 1.27 has no such note and means the louder one)
    roomSide->levelHeard = [this] (int l) { if (l != masonryLevel.load()) setMasonryLevel (l); };

    // Summoner Link. Left out: what is set once for the track, and the seed (another room at every step)
    strings = std::make_unique<sk::sa::PuppetStrings> (*this, apvts, "Hollow", hp::ids, hp::Count, std::initializer_list<const char*> { "seed", "stereoIn", "preview", "stereoTrack", "feedAll", "afterMasonry" });
}

bool HollowAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // 7.1 (8 outputs), 5.1 (6 outputs: sides and rears share the surrounds), or stereo
    // (2 outputs: always the headphone preview)
    return sk::sa::layoutOk (layouts, 1, numOut);
}

hollow::Params HollowAudioProcessor::readParams (bool audio) const
{
    hollow::Params p;
    auto f = [this, audio] (int i) { return audio ? now (i) : raw (i); };
    auto n = [&f] (int i) { return (int) std::lround (f (i)); };

    p.roomW = f (hp::RoomW); p.roomD = f (hp::RoomD); p.roomH = f (hp::RoomH);
    sourcePosition (p.srcX, p.srcY, p.srcZ, audio);
    p.lisX = f (hp::LisX); p.lisY = f (hp::LisY); p.lisZ = f (hp::LisZ);
    p.sizeScale = f (hp::Size); p.seed = n (hp::Seed);
    p.material[0] = n (hp::MatW); p.material[1] = n (hp::MatE); p.material[2] = n (hp::MatN);
    p.material[3] = n (hp::MatS); p.material[4] = n (hp::MatFloor); p.material[5] = n (hp::MatCeil);
    p.occupancy = f (hp::Occupancy); p.openness = f (hp::Openness);
    p.openSpeed = f (hp::OpenSpeed); p.outsideType = n (hp::OutsideType); p.outsideLevelDb = f (hp::OutsideLevel);
    p.chamberOn = n (hp::ChamberOn); p.chamberSize = f (hp::ChamberSize); p.chamberMaterial = n (hp::ChamberMat);
    p.chamberDecay = f (hp::ChamberDecay); p.doorway = f (hp::Doorway); p.chamberLevelDb = f (hp::ChamberLevel);
    p.axisAmount = f (hp::Axis); p.lowDecayMult = f (hp::LowDecay); p.highDecayMult = f (hp::HighDecay);
    p.decayMult = f (hp::Decay); p.brightness = f (hp::Bright); p.endless = f (hp::Endless);
    p.sourceChamber = n (hp::SourceRoom); p.preDelayMs = f (hp::PreDelay); p.onsetMs = f (hp::Onset); p.stereoIn = n (hp::StereoIn); p.natural = n (hp::Natural); p.autoTiming = n (hp::AutoTiming);
    p.tailLevelDb = f (hp::TailLevel); p.lfeSend = f (hp::LfeSend);
    p.afterMasonry = f (hp::AfterMasonry) < 0.5f ? 0 : (outChannels.load() == 2 || f (hp::FeedAll) > 0.5f) ? 1 : 2;
    p.masonryLevel = sk::room::roomLevelGain (masonryLevel.load());
    p.bassModes = f (hp::BassModes) * 0.01f;
    p.character = f (hp::Character) * 0.01f;
    p.trimDb = 0.0f;   // the output trim is applied here, to dry and tail together
    return p;
}

void HollowAudioProcessor::prepareToPlay (double sampleRate, int)
{
    fs = sampleRate > 0.0 ? sampleRate : 44100.0;

    engine->setParams (readParams());
    engine->prepare (fs, chunk);   // allocates: only here

    outStage.softCeiling = true;   // 2026-12-14 audit: Natural at a long distance or a big room could pass 0 dBFS
    outStage.prepare (fs, raw (hp::Mix), raw (hp::Trim));
}

void HollowAudioProcessor::processInner (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numIn      = getTotalNumInputChannels();
    const int outCh      = getTotalNumOutputChannels();
    outChannels.store (outCh);
    if (buffer.getNumChannels() < juce::jmax (2, outCh))
    {
        buffer.clear();
        return;
    }

    strings->begin (getPlayHead(), fs, buffer, numIn);
    const bool stereoInput = numIn >= 2;
    const bool preview     = outCh == 2 ? now (hp::StereoWet) < 0.5f : now (hp::Preview) > 0.5f;

    engine->setParams (readParams (true));   // once per block, audio thread

    // a stereo track: the dry sound stays as it is, unless the old way (all of it through the headphone model) is chosen
    outStage.stereoMode = (int) std::lround (now (hp::StereoWet));
    outStage.setTargets (now (hp::Mix), now (hp::Trim));

    const int nIn = juce::jmin (numIn, (int) numOut, buffer.getNumChannels());
    float* ch[numOut] = {};
    for (int i = 0; i < juce::jmin (numOut, buffer.getNumChannels()); ++i)
        ch[i] = buffer.getWritePointer (i);

    // a bad sample (NaN or infinity) from the plugin before this one becomes silence: it stayed in the headphone filters until a reload
    for (int c = 0; c < nIn; ++c)
        for (int n = 0; n < numSamples; ++n)
            if (! (std::abs (ch[c][n]) < 1.0e4f)) ch[c][n] = 0.0f;   // (also a finite but absurd one, +80 dBFS and up: it rang in the room for seconds)

    for (int s0 = 0; s0 < numSamples; s0 += chunk)
    {
        const int len = juce::jmin (chunk, numSamples - s0);

        // inputs first: the output channels share the buffer
        for (int n = 0; n < len; ++n)
        {
            inL[n] = ch[0][s0 + n];
            inR[n] = stereoInput && ch[1] != nullptr ? ch[1][s0 + n] : inL[n];
        }
        // the track's other channels (a 5.1 or 7.1 track): they stay in the track as dry sound, and the room hears them if asked to
        const float* all[numOut] = {};
        for (int c = 0; c < nIn; ++c) { std::copy (ch[c] + s0, ch[c] + s0 + len, inAll[c]); all[c] = inAll[c]; }
        const float* feedL = inL; const float* feedR = inR;
        if (nIn > 2 && now (hp::FeedAll) > 0.5f)
        {
            for (int n = 0; n < len; ++n) sk::sa::foldInput (all, nIn, n, fold[0][n], fold[1][n]);
            feedL = fold[0]; feedR = fold[1];
        }

        float* eo[numOut];
        for (int c = 0; c < numOut; ++c) eo[c] = eOut[c];
        engine->process (feedL, stereoInput ? feedR : nullptr, eo, len);

        outStage.render (eo, inL, inR, getTotalNumInputChannels() < 2 ? 0.7071f : 1.0f, ch, outCh, preview, s0, len, nIn > 2 ? all : nullptr, nIn);   // (2026-12-14: a mono track's dry went to L and R at full level, 3 dB hot; the stage documents 0.7071)
    }
    strings->end (buffer, fs);
}

//==============================================================================
// Room link
void HollowAudioProcessor::currentRoom (sk::room::RoomData& rd) const
{
    auto p = readParams();
    p.srcX = raw (hp::SrcX); p.srcY = raw (hp::SrcY); p.srcZ = raw (hp::SrcZ);
    p.toRoom (rd);
    rd.distScale = linkDist.load();
}

void HollowAudioProcessor::sourcePosition (float& x, float& y, float& z, bool audio) const
{
    const auto v = [this, audio] (int i) { return audio ? now (i) : raw (i); };
    sk::room::RoomData rd;
    rd.w = v (hp::RoomW); rd.d = v (hp::RoomD); rd.h = v (hp::RoomH); rd.sizeScale = v (hp::Size);
    rd.srcX = v (hp::SrcX); rd.srcY = v (hp::SrcY); rd.srcZ = v (hp::SrcZ);
    rd.lisX = v (hp::LisX); rd.lisY = v (hp::LisY); rd.lisZ = v (hp::LisZ);
    rd.distScale = linkDist.load();
    sk::room::effectiveSource (rd, x, y, z);
}

void HollowAudioProcessor::bakeDistance()
{
    if (linkDist.load() == 1.0f) return;
    float v[3]; sourcePosition (v[0], v[1], v[2]);
    setLinkDistance (1.0f);
    for (int i = 0; i < 3; ++i)
        if (auto* q = param (hp::SrcX + i)) q->setValueNotifyingHost (q->convertTo0to1 (v[i]));
}

juce::String HollowAudioProcessor::roomToText() const
{
    sk::room::RoomData rd;
    currentRoom (rd);
    return juce::String (sk::room::toText (rd));
}

bool HollowAudioProcessor::applyRoomText (const juce::String& text)
{
    // start from the current room, so keys missing in the file keep their value
    sk::room::RoomData rd;
    currentRoom (rd);
    if (! sk::room::fromText (text.toStdString(), rd))
        return false;
    applyRoom (rd, false);
    return true;
}

void HollowAudioProcessor::applyRoom (const sk::room::RoomData& rd, bool quiet)
{
    const hollow::Params q = hollow::Params::fromRoom (rd);

    const struct { int idx; float v; } set[] = {
        { hp::RoomW, q.roomW }, { hp::RoomD, q.roomD }, { hp::RoomH, q.roomH },
        { hp::SrcX, q.srcX }, { hp::SrcY, q.srcY }, { hp::SrcZ, q.srcZ },
        { hp::LisX, q.lisX }, { hp::LisY, q.lisY }, { hp::LisZ, q.lisZ },
        { hp::Size, q.sizeScale }, { hp::Seed, (float) juce::jlimit (0, 999, q.seed) },
        { hp::MatW, (float) q.material[0] }, { hp::MatE, (float) q.material[1] }, { hp::MatN, (float) q.material[2] },
        { hp::MatS, (float) q.material[3] }, { hp::MatFloor, (float) q.material[4] }, { hp::MatCeil, (float) q.material[5] },
        { hp::Occupancy, q.occupancy }, { hp::Openness, q.openness } };

    std::vector<std::pair<juce::RangedAudioParameter*, float>> changes;
    for (auto& c : set)
        changes.push_back ({ param (c.idx), c.v });
    if (quiet) sk::sa::applyQuiet (undoParams(), editorState, changes);
    else       sk::sa::applyAsOneUndo (undoParams(), editorState, changes);   // one gesture group, exactly one undo step
    setLinkDistance (rd.distScale);
}

//==============================================================================
juce::AudioProcessorEditor* HollowAudioProcessor::createEditor()
{
    auto* w = new sk::extra::ScaledWindow (*this, std::make_unique<HollowAudioProcessorEditor> (*this),
                                           HollowAudioProcessorEditor::designW, HollowAudioProcessorEditor::designH, editorState.uiScale);
    w->softwareRenderer = false;   // 1.11.3: the host's own renderer, as before 2026-11-20 (the window lagged the whole DAW on the software one)
    return w;
}

void HollowAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    sk::sa::saveState (apvts, editorState, currentPreset.load(), destData);
}

void HollowAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const int p = sk::sa::loadState (apvts, editorState, data, sizeInBytes, presetCount());
    if (p < 0) return;
    currentPreset.store (p);
    linkDist.store (juce::jlimit (0.25f, 4.0f, (float) (double) apvts.state.getProperty ("linkDist", 1.0)));
    masonryLevel.store ((int) apvts.state.getProperty ("masonryLevel", (int) sk::room::kLevelFull) == sk::room::kLevelFull ? sk::room::kLevelFull : sk::room::kLevelLower);
    if (! sk::sa::stateHasParam (data, sizeInBytes, hp::ids[hp::StereoWet]))   // a session from before it existed keeps its sound on a stereo track
        if (auto* q = param (hp::StereoWet)) q->setValueNotifyingHost (0.0f);
    if (! sk::sa::stateHasParam (data, sizeInBytes, hp::ids[hp::Character]))   // and one from before the game materials keeps the measured ones
        if (auto* q = param (hp::Character)) q->setValueNotifyingHost (0.0f);
}

SK_STANDALONE_ENTRY (HollowAudioProcessor)
