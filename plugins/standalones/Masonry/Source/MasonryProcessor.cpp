#include "MasonryProcessor.h"
#include "MasonryEditor.h"
#include "SummonerKit/SkRoom.h"
#include "SummonerKit/SkRoomLevel.h"
#include "SummonerKit/SkRoomPresets.h"
#include <string>
#include <cmath>
#include <algorithm>
#include <vector>

// Output order (WAV / FFmpeg 7.1): L R C LFE Lb Rb Ls Rs
const char* MasonryAudioProcessor::channelNames[MasonryAudioProcessor::numOut] =
    { "L", "R", "C", "LFE", "Lb", "Rb", "Ls", "Rs" };

//==============================================================================
// Factory presets. A preset sets the Room / Slapback parameters (everything except
// Mix, Output (trim), LFE send, Centre on/off, Stereo sources and the Headphone preview).
namespace
{
    using masonry::Params;
    using namespace masonry;

    struct Preset { const char* name; Params p; };

    // the parameters a factory preset sets, in the order of presetValues()
    constexpr int presetIdx[] = {
        mp::Mode, mp::PreDelay,
        mp::RoomW, mp::RoomD, mp::RoomH, mp::SrcX, mp::SrcY, mp::SrcZ, mp::LisX, mp::LisY, mp::LisZ,
        mp::Size, mp::Dist, mp::Fade, mp::Reflect, mp::Diffuse, mp::Seed,
        mp::MatW, mp::MatE, mp::MatN, mp::MatS, mp::MatFloor, mp::MatCeil, mp::MaxOrder,
        mp::Move, mp::Speed, mp::Loop, mp::LineAx, mp::LineAy, mp::LineBx, mp::LineBy, mp::Orbit, mp::PathScale, mp::Doppler,
        mp::SlapDist, mp::SlapSync, mp::SlapNote, mp::SlapLevel, mp::SlapRepeats, mp::SlapTone, mp::SlapWidth,
        mp::Slap2On, mp::Slap2Dist, mp::Slap2Level,
        mp::Exaggerate, mp::Bright, mp::Giant, mp::Physical,   // 2026-12-14 audit: a preset sets these too
        mp::BassModes   // 1.26.0: some presets turn it on, so every preset sets it
    };
    constexpr int numPresetIdx = (int) (sizeof (presetIdx) / sizeof (presetIdx[0]));

    std::vector<float> presetValues (const Params& p)
    {
        std::vector<float> v;
        v.reserve ((size_t) numPresetIdx);
        auto add = [&v] (float x) { v.push_back (x); };
        add ((float) p.mode); add (p.preDelayMs);
        add (p.roomW); add (p.roomD); add (p.roomH); add (p.srcX); add (p.srcY); add (p.srcZ); add (p.lisX); add (p.lisY); add (p.lisZ);
        add (p.sizeScale); add (p.distScale); add (p.fadeOutMs); add (p.reflectPct); add (p.diffuse); add ((float) p.seed);
        for (int m : p.material) add ((float) m);
        add ((float) p.maxOrder);
        add ((float) p.moveMode); add (p.moveSpeed); add ((float) p.moveLoop);
        add (p.lineAx); add (p.lineAy); add (p.lineBx); add (p.lineBy); add (p.orbitRadius); add (p.pathScale); add ((float) p.doppler);
        add (p.slapDistM); add ((float) p.slapSync); add ((float) p.slapNote); add (p.slapLevelDb); add (p.slapRepeats);
        add (p.slapToneHz); add (p.slapWidth); add ((float) p.slap2On); add (p.slap2DistM); add (p.slap2LevelDb);
        add (p.exaggerate); add (p.brightness); add (p.giant); add ((float) p.physical);
        add (p.bassModes * 100.0f);
        return v;
    }

    const std::vector<Preset>& ownPresets()
    {
        static const std::vector<Preset> list = []
        {
            std::vector<Preset> L;
            auto room = [&L] (const char* name, float w, float d, float h, float sx, float sy, float lx, float ly,
                              int mW, int mE, int mN, int mS, int mF, int mC,
                              float fade, float refl, float diff, int seed, float pre)
            {
                Params p;
                p.mode = ModeRoom; p.preDelayMs = pre;
                p.roomW = w; p.roomD = d; p.roomH = h;
                p.srcX = sx; p.srcY = sy; p.srcZ = 1.6f; p.lisX = lx; p.lisY = ly; p.lisZ = 1.6f;
                p.material[0] = mW; p.material[1] = mE; p.material[2] = mN; p.material[3] = mS; p.material[4] = mF; p.material[5] = mC;
                p.fadeOutMs = fade; p.reflectPct = refl; p.diffuse = diff; p.seed = seed;
                L.push_back ({ name, p });
                return (int) L.size() - 1;
            };
            auto slap = [&L] (const char* name, float dist, bool sync, int note, float lvl, float rep, float tone, float width,
                              bool second, float d2, float l2)
            {
                Params p;
                p.mode = ModeSlapback;
                p.slapDistM = dist; p.slapSync = sync ? 1 : 0; p.slapNote = note; p.slapLevelDb = lvl; p.slapRepeats = rep;
                p.slapToneHz = tone; p.slapWidth = width; p.slap2On = second ? 1 : 0; p.slap2DistM = d2; p.slap2LevelDb = l2;
                L.push_back ({ name, p });
            };

            room ("Corridor", 3.0f, 22.0f, 3.5f, 1.5f, 6.0f, 1.5f, 12.0f,
                  MatStone, MatStone, MatStone, MatStone, MatFlagstone, MatVaultedStone, 600.f, 100.f, 0.25f, 11, 0.f);
            room ("Crypt", 6.0f, 10.0f, 3.0f, 3.0f, 2.5f, 3.0f, 7.0f,
                  MatVaultedStone, MatVaultedStone, MatVaultedStone, MatVaultedStone, MatFlagstone, MatVaultedStone, 900.f, 110.f, 0.4f, 7, 6.f);
            room ("Courtyard", 20.0f, 24.0f, 12.0f, 10.0f, 8.0f, 10.0f, 17.0f,
                  MatStone, MatStone, MatStone, MatStone, MatFlagstone, MatOpenAir, 500.f, 90.f, 0.35f, 4, 0.f);
            room ("Tavern", 9.0f, 7.0f, 3.0f, 4.5f, 2.5f, 4.5f, 5.0f,
                  MatWood, MatWood, MatPlaster, MatTapestry, MatWood, MatWood, 220.f, 95.f, 0.5f, 9, 0.f);
            room ("Cellar", 5.0f, 6.0f, 2.4f, 2.5f, 1.8f, 2.5f, 4.4f,
                  MatStone, MatStone, MatStone, MatStone, MatEarth, MatWood, 250.f, 100.f, 0.3f, 13, 0.f);
            room ("Throne Room", 18.0f, 40.0f, 14.0f, 9.0f, 6.0f, 9.0f, 30.0f,
                  MatStone, MatStone, MatTapestry, MatStone, MatFlagstone, MatVaultedStone, 1200.f, 105.f, 0.35f, 3, 12.f);
            room ("Cave Mouth", 14.0f, 22.0f, 8.0f, 7.0f, 8.0f, 7.0f, 17.0f,
                  MatStone, MatStone, MatStone, MatOpenAir, MatEarth, MatStone, 800.f, 100.f, 0.6f, 21, 0.f);
            room ("Wooden Hut", 5.0f, 4.0f, 2.6f, 2.5f, 1.2f, 2.5f, 3.0f,
                  MatWood, MatWood, MatWood, MatWood, MatWood, MatWood, 150.f, 100.f, 0.3f, 2, 0.f);
            room ("Glass Atrium", 16.0f, 16.0f, 10.0f, 8.0f, 4.0f, 8.0f, 11.0f,
                  MatGlass, MatGlass, MatGlass, MatGlass, MatFlagstone, MatGlass, 700.f, 110.f, 0.2f, 5, 0.f);

            room ("Stone Stairwell", 3.5f, 3.5f, 14.0f, 1.8f, 1.2f, 1.8f, 2.4f,
                  MatStone, MatStone, MatStone, MatStone, MatFlagstone, MatStone, 1000.f, 100.f, 0.3f, 8, 0.f);
            room ("Library", 14.0f, 10.0f, 5.0f, 7.0f, 3.0f, 7.0f, 7.0f,
                  MatWood, MatWood, MatWood, MatPlaster, MatCarpet, MatWood, 350.f, 95.f, 0.5f, 15, 0.f);
            room ("Dungeon Cell", 3.0f, 3.0f, 2.5f, 1.5f, 0.8f, 1.5f, 2.2f,
                  MatStone, MatStone, MatStone, MatMetal, MatEarth, MatStone, 300.f, 100.f, 0.2f, 17, 0.f);
            room ("Chapel", 8.0f, 18.0f, 9.0f, 4.0f, 3.0f, 4.0f, 13.0f,
                  MatStone, MatStone, MatStone, MatStone, MatFlagstone, MatVaultedStone, 1400.f, 105.f, 0.35f, 31, 8.f);
            room ("Ship's Hold", 8.0f, 26.0f, 4.0f, 4.0f, 6.0f, 4.0f, 19.0f,
                  MatWood, MatWood, MatWood, MatWood, MatWood, MatWood, 450.f, 100.f, 0.4f, 23, 0.f);
            room ("Bathhouse", 12.0f, 14.0f, 6.0f, 6.0f, 4.0f, 6.0f, 10.0f,
                  MatFlagstone, MatFlagstone, MatStone, MatStone, MatWater, MatVaultedStone, 900.f, 105.f, 0.3f, 27, 0.f);
            room ("Cathedral", 24.0f, 60.0f, 25.0f, 12.0f, 8.0f, 12.0f, 44.0f,
                  MatStone, MatStone, MatStone, MatStone, MatFlagstone, MatVaultedStone, 1800.f, 105.f, 0.4f, 5, 30.f);
            room ("Padded Booth", 2.5f, 2.5f, 2.3f, 1.2f, 0.8f, 1.2f, 1.7f,
                  MatTapestry, MatTapestry, MatTapestry, MatTapestry, MatCarpet, MatTapestry, 100.f, 100.f, 0.2f, 33, 0.f);
            room ("Warehouse", 30.0f, 50.0f, 9.0f, 15.0f, 10.0f, 15.0f, 36.0f,
                  MatMetal, MatMetal, MatMetal, MatMetal, MatFlagstone, MatMetal, 1100.f, 100.f, 0.35f, 37, 10.f);
            room ("Marble Bath", 6.0f, 9.0f, 4.0f, 3.0f, 2.0f, 3.0f, 6.5f,
                  MatGlass, MatGlass, MatFlagstone, MatFlagstone, MatFlagstone, MatGlass, 900.f, 110.f, 0.25f, 41, 0.f);

            slap ("Canyon Slap",  120.0f, false, 4, -4.0f, 2.5f, 3500.f, 0.6f, true, 165.0f, -10.0f);
            slap ("Castle Slap",   45.0f, false, 4, -3.0f, 1.0f, 5000.f, 0.4f, true,  78.0f,  -9.0f);
            slap ("Street Slap",   25.0f, true,  4, -6.0f, 1.0f, 7000.f, 0.5f, false, 60.0f,  -9.0f);   // tempo-synced 1/8

            // Moving Footsteps: the source orbits the listener (source centre = listener position)
            {
                const int i = room ("Moving Footsteps", 14.0f, 12.0f, 4.5f, 7.0f, 6.0f, 7.0f, 6.0f,
                                    MatStone, MatStone, MatPlaster, MatStone, MatFlagstone, MatWood, 450.f, 100.f, 0.35f, 6, 0.f);
                Params& p = L[(size_t) i].p;
                p.moveMode = MoveOrbit; p.moveSpeed = 1.6f; p.moveLoop = 1; p.orbitRadius = 2.5f; p.doppler = 0;
            }
            // Flyby: the source crosses the room in a line, with Doppler
            {
                const int i = room ("Flyby", 24.0f, 16.0f, 8.0f, 12.0f, 3.0f, 12.0f, 12.0f,
                                    MatStone, MatStone, MatStone, MatStone, MatFlagstone, MatOpenAir, 500.f, 95.f, 0.3f, 8, 0.f);
                Params& p = L[(size_t) i].p;
                p.moveMode = MoveLine; p.moveSpeed = 14.0f; p.moveLoop = 1; p.doppler = 1;
                p.lineAx = 1.5f; p.lineAy = 3.0f; p.lineBx = 22.5f; p.lineBy = 3.0f;
            }
            L.push_back ({ "Default Room", Params {} });   // 1.19.0: what a new instance opens as (it opened as "Tavern *" over this room)
            return L;
        }();
        return list;
    }

    // 1.13.0: the rooms Masonry and Hollow share (SkRoomPresets.h) come first, in the same order and with the same names in both plugins; a room
    // Masonry already had keeps its own reflections, one it did not have gets a default set; size, walls, seed and places are the shared table's (1.23.0). Masonry's own extras (the slapbacks and the
    // moving sources) follow.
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
                p.mode = ModeRoom; p.preDelayMs = rp.preDelayMs;
                sk::room::setPresetRoom (p, rp);
                p.fadeOutMs = std::clamp (80.0f * std::cbrt (rp.w * rp.d * rp.h), 100.0f, 1800.0f); p.reflectPct = 100.0f; p.diffuse = 0.35f;
                // the rooms that are Hollow's (a crowd, a chamber, an opening): Masonry has no tail for those, so a crowd scatters and soaks the
                // reflections, and a second room behind them keeps a longer fade
                const std::string n (rp.name);
                if (n == "Full Tavern")       { p.reflectPct = 80.0f;  p.diffuse = 0.65f; p.fadeOutMs = 180.0f; }
                else if (n == "Empty Tavern") { p.reflectPct = 105.0f; p.diffuse = 0.25f; p.fadeOutMs = 280.0f; }
                else if (n == "Party Next Door") { p.diffuse = 0.5f; }
                else if (n == "Chapel Behind the Door" || n == "Hall with Chapel" || n == "Cave with Back Chamber") { p.fadeOutMs = std::min (1800.0f, p.fadeOutMs * 1.25f); }
                out.push_back ({ rp.name, p });
            }
            for (size_t i = 0; i < own.size(); ++i) if (! used[i]) out.push_back (own[i]);
            const size_t defaultAt = out.size() - 1;       // "Default Room"
            for (const auto& mr : sk::room::modeRooms())   // 1.26.0: last, after "Default Room"
            {
                const auto& rp = mr.room;
                Params p;
                p.mode = ModeRoom; p.preDelayMs = 0.0f;
                sk::room::setPresetRoom (p, rp);
                p.fadeOutMs = std::clamp (80.0f * std::cbrt (rp.w * rp.d * rp.h), 100.0f, 1800.0f); p.reflectPct = 100.0f; p.diffuse = 0.3f; p.bassModes = mr.bassModes;
                out.push_back ({ rp.name, p });
            }
            // 1.14.0: every preset sets both modes. A room gets the slapback its far wall would give (the echo from the far wall, toned by its material);
            // a slapback gets an open yard with a wall at that distance, so switching Mode after a preset always lands on something fitting.
            for (auto& pr : out)
            {
                Params& q = pr.p;
                if (q.mode == ModeRoom)
                {
                    q.slapDistM = std::clamp (q.roomD - q.lisY, 2.0f, 60.0f);
                    q.slapSync = 0; q.slapNote = 4; q.slapRepeats = 1.0f; q.slapWidth = 0.5f; q.slap2On = 0;
                    q.slapLevelDb = -6.0f; q.slap2DistM = std::clamp (q.slapDistM * 1.8f, 2.0f, 170.0f); q.slap2LevelDb = -10.0f;
                    switch (q.material[2])   // the far (north) wall
                    {
                        case MatGlass: case MatMetal: case MatStone: case MatFlagstone: case MatVaultedStone: q.slapToneHz = 8000.0f; break;
                        case MatTapestry: case MatCarpet: case MatEarth: q.slapToneHz = 3500.0f; break;
                        case MatOpenAir: q.slapToneHz = 4500.0f; break;
                        default: q.slapToneHz = 5500.0f; break;
                    }
                }
                else
                {
                    const float d = q.slapDistM;
                    q.roomD = std::clamp (d + 6.0f, 8.0f, 60.0f); q.roomW = std::clamp (q.roomD * 0.6f, 10.0f, 40.0f); q.roomH = std::clamp (q.roomD * 0.35f, 4.0f, 20.0f);
                    q.srcX = q.roomW * 0.5f; q.srcY = 2.0f; q.srcZ = 1.6f; q.lisX = q.roomW * 0.5f; q.lisY = 3.0f; q.lisZ = 1.6f;
                    q.material[0] = MatStone; q.material[1] = MatStone; q.material[2] = MatStone; q.material[3] = MatOpenAir;
                    q.material[4] = MatEarth; q.material[5] = MatOpenAir;
                    q.fadeOutMs = 800.0f; q.reflectPct = 100.0f; q.diffuse = 0.4f;
                }
            }
            out[defaultAt].p = Params {};   // 1.19.0: "Default Room" is exactly the default (the pass above would give it the slapback of its far wall)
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

int MasonryAudioProcessor::presetCount() { return (int) presets().size(); }
int MasonryAudioProcessor::getNumPrograms() { return presetCount(); }

juce::String MasonryAudioProcessor::presetName (int index)
{
    return juce::isPositiveAndBelow (index, presetCount()) ? juce::String (presets()[(size_t) index].name) : juce::String();
}

void MasonryAudioProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, presetCount()))
        return;
    const auto v = presetValues (presets()[(size_t) index].p);
    for (int i = 0; i < numPresetIdx; ++i)
        if (auto* p = param (presetIdx[i]))
            p->setValueNotifyingHost (p->convertTo0to1 (v[(size_t) i]));
    currentPreset.store (index);
    apvts.state.setProperty ("preset", index, nullptr);
    editorState.userPreset.clear();
}

bool MasonryAudioProcessor::presetIsEdited() const
{
    const int idx = juce::jlimit (0, presetCount() - 1, currentPreset.load());
    const auto v = presetValues (presets()[(size_t) idx].p);
    for (int i = 0; i < numPresetIdx; ++i)
        if (std::abs (raw (presetIdx[i]) - v[(size_t) i]) > presetEps * std::max (1.0f, std::abs (v[(size_t) i])))
            return true;
    return false;
}

sk::extra::ParamSet MasonryAudioProcessor::presetParams()
{
    juce::StringArray ids;
    for (int i = 0; i < numPresetIdx; ++i) ids.add (mp::ids[presetIdx[i]]);
    for (int i : { (int) mp::Trim, (int) mp::LfeSend, (int) mp::UseCentre, (int) mp::Stereo }) ids.add (mp::ids[i]);
    return { apvts, ids, { { mp::ids[mp::BassModes], 0.0f } } };   // a preset saved before Bass Modes was part of presets has it off
}

sk::extra::ParamSet MasonryAudioProcessor::undoParams()
{
    juce::StringArray ids;
    for (int i = 0; i < mp::Count; ++i)
        if (i != mp::Preview) ids.add (mp::ids[i]);
    return { apvts, ids };
}

//==============================================================================
juce::String MasonryAudioProcessor::paramHelp (const juce::String& id) const
{
    static const juce::String materials =
        "Materials: Stone (hard and bright, the reference). Wood (about 1 dB quieter per bounce, thin in the bass). Plaster (smooth, slightly dull). "
        "Tapestry (soft: 3 to 5 dB quieter per bounce in the mids and highs, a muffled smear). Glass (bright, but thin in the bass, crisp and clean). Flagstone (hard floor, a touch darker than stone). "
        "Vaulted stone (the most reflective, a darker ring). Open air (no wall: only a faint, dull echo from far away). "
        "Carpet (3 to 5 dB quieter per bounce in the mids and highs, but it keeps its bass: dull). Metal (the brightest and loudest, a hard clean ring). "
        "Earth (soft ground, 2 to 4 dB quieter per bounce, dark). Water (bright, almost like glass).";

    if (id == "mode")        return "Room: early reflections of a box-shaped room around you (the sound of the walls, without a reverb tail). Slapback: a clean echo off a distant wall, like a canyon, a castle or a street.";
    if (id == "preDelayMs")  return "Extra time before every reflection or echo. Moves the whole pattern later, away from the dry sound.";
    if (id == "trimDb")      return "Overall output level (dry and reflections together).";
    if (id == "lfeSend")     return "Share of the low end of the reflections sent to the LFE channel. 0 keeps the LFE silent.";
    if (id == "useCentre")   return "On: front reflections use the centre speaker. Off: they are placed between the front left and right speakers.";
    if (id == "roomW")       return "Room width, west to east, in metres.";
    if (id == "roomD")       return "Room depth, north to south, in metres. You face north (up on the plan).";
    if (id == "roomH")       return "Room height in metres. The ceiling is the highest surface.";
    if (id == "srcX" || id == "srcY" || id == "srcZ")   return "Where the sound is, in metres. Drag the source dot on the plan. With a moving source this is the centre of the movement.";
    if (id == "lisX" || id == "lisY" || id == "lisZ")   return "Where you listen, in metres. Drag the listener dot on the plan. You always face north.";
    if (id == "sizeScale")   return "Scales the whole room, the source and the listener together: 1 is as drawn, 2 is a room twice as large, with twice the delays.";
    if (id == "distScale")   return "Scales the distance between the source and you, inside the room: more is further away (a smaller direct sound against the reflections), less is closer.";
    if (id == "fadeOutMs")   return "How long the reflections last. The first half is at full level, then they taper to nothing at this time (counted after the direct sound). It only changes the sound when it is shorter than the room's own echo field (the last tap in the echogram: about 40 ms in a small room, 100 to 300 ms in a hall); above that it does nothing.";
    if (id == "exaggerate")  return "EXAGGERATE: makes the room more obvious than physics says. The quiet reflections are lifted most and everything gets a little louder, so even a small or soft room reads as a space. 0 is the physical room.";
    if (id == "brightness")  return "BRIGHTNESS: darker to the left, brighter to the right. Moves the cutoff of every reflection's filter, on top of what the materials and the air do.";
    if (id == "giant")       return "GIANT: makes the same room sound that many times bigger by stretching every reflection's delay (up to 10 times), without changing the levels or the tail window. For impossible halls and canyons.";
    if (id == "reflectPct")  return "Level of all reflections against the dry sound. 100% is the room as it is meant to sound; the options menu has Room Level, for the louder rooms of versions before 1.28.";
    if (id == "roomLevel")   return "ROOM LEVEL: how loud Room mode is against the dry sound. Normal is 10 dB lower than Masonry was before version 1.28. As before 1.28 is the old level: projects saved with an older version open with it, so their mix does not change. Slapback is the same in both.";
    if (id == "diffuse")     return "Roughens the walls: each reflection gets a small random delay and level change, and the first ones get extra small echoes. 0 is a perfect, mathematical room.";
    if (id == "seed")        return "Picks the random layout of the roughness. The same number always sounds the same. 0 puts the walls exactly where they are drawn; any other number nudges each wall by up to 1.5%. Diffuse still scatters the echoes whatever the seed.";
    if (id == "matW")        return "Material of the west wall (left of the plan). " + materials;
    if (id == "matE")        return "Material of the east wall (right of the plan). " + materials;
    if (id == "matN")        return "Material of the north wall (top of the plan, in front of you). " + materials;
    if (id == "matS")        return "Material of the south wall (bottom of the plan, behind you). " + materials;
    if (id == "matFloor")    return "Material of the floor. " + materials;
    if (id == "matCeil")     return "Material of the ceiling. " + materials;
    if (id == "character")   return "MATERIAL CHARACTER: how far apart the materials sound. At 0% they behave as measured, where stone, metal and vaulted stone differ very little. At 100% they behave as a game would have them: stone long, wood warm, glass thin and bright, metal ringing, cloth and carpet dead, earth muffled.";
    if (id == "bassModes")   return "BASS MODES: the room rings at its own low frequencies, as a real box room does below about 200 Hz. Which notes boom follows the room's size; how strongly follows where the source and the listener stand; how long follows the surfaces. 100% is the level of the room, 0% is off. A large hall has few or none. With Masonry and Hollow on the same track, turn it on in one of them only.";
    if (id == "physical")    return "On: every surface comes from the same absorption table as Hollow and Atlas (stone and metal bounce nearly all of the sound back, carpet and tapestry absorb the highs). Off: the older, deader classic surfaces.";
    if (id == "maxOrder")    return "How many bounces are followed: 1 is the walls only, 2 to 4 add reflections that bounce off two to four surfaces (4 fills the early field more, and costs more).";
    if (id == "stereoSources") return "Off: the left and right inputs are mixed into one source. On: left and right are two sources one metre apart.";
    if (id == "moveMode")    return "Moves the source while the audio plays. Still: it stays put. Line: back and forth between A and B (drag A and B on the plan). Orbit: a circle round the source dot. Fig-8: a figure of eight round it. Path: a fixed looping curve through the room.";
    if (id == "moveSpeed")   return "How fast the source moves, in metres per second.";
    if (id == "moveLoop")    return "On: the movement repeats (Line goes back and forth). Off: one pass, then the source stops.";
    if (id == "lineAx" || id == "lineAy" || id == "lineBx" || id == "lineBy") return "The ends of the Line movement. Drag A and B on the plan.";
    if (id == "orbitRadius") return "Radius of the Orbit, or half the width of the Fig-8, in metres.";
    if (id == "pathScale")   return "Size of the Path curve, as a share of the room.";
    if (id == "doppler")     return "On: a moving source changes pitch as it passes, like a real one. Off: the delay glides gently, with no audible pitch change.";
    if (id == "slapDistM")   return "Distance to the wall that sends the echo back, in metres. The echo comes 2 x distance / the speed of sound later (25 m is about 146 ms).";
    if (id == "slapSync")    return "On: the echo time follows the host tempo and the note below, instead of the distance.";
    if (id == "slapNote")    return "Echo time as a note value at the host tempo (T = triplet, D = dotted). Used when Sync is on.";
    if (id == "slapLevelDb") return "Level of the first echo, in dB.";
    if (id == "slapRepeats") return "How many more echoes follow the first, each quieter. The last one sits 30 dB down. 0 is a single echo.";
    if (id == "slapToneHz")  return "Brightness of the echoes. Each repeat is darker than the one before; lower is duller.";
    if (id == "slapWidth")   return "Spreads the echoes: they alternate left and right and walk round the room. 0 puts them all in the centre.";
    if (id == "slap2On")     return "Adds a second, further wall with its own echoes.";
    if (id == "slap2DistM")  return "Distance to the second wall, in metres.";
    if (id == "slap2LevelDb") return "Level of the first echo of the second wall, in dB.";
    if (id == "mix")         return "Balance between the dry sound and the reflections. At 50% both are at full level; above, the dry sound fades out; 100% is reflections only (for a send).";
    if (id == "stereoTrack") return "What a stereo track gets. Headphones: the dry sound is untouched and the room goes round your head. Speakers: the dry sound is untouched and the surround channels are folded into left and right. Headphones, dry too: the way it was before (the dry sound passes the headphone model as well, about 6 dB quieter), kept for older sessions. No effect on a surround track.";
    if (id == "feedAll")     return "Off: the room hears the front left and right of a surround track. On: it hears the centre and the surrounds too (3 dB down, never the LFE). Either way the other channels stay in the track as dry sound.";
    if (id == "preview")     return "Hear the surround result on headphones: all the speakers are rendered binaurally to outputs 1 and 2. For checking only, turn it off to render.";
    return {};
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout MasonryAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addF = [&layout] (int idx, const juce::String& name, float lo, float hi, float step, float def,
                           const juce::String& unit, float centre = 0.0f)
    {
        juce::NormalisableRange<float> r (lo, hi, step);
        if (centre > lo && centre < hi) r.setSkewForCentre (centre);
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { mp::ids[idx], 1 }, name, r, def,
            juce::AudioParameterFloatAttributes().withLabel (unit)));
    };
    auto addB = [&layout] (int idx, const juce::String& name, bool def)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { mp::ids[idx], 1 }, name, def));
    };
    auto addI = [&layout] (int idx, const juce::String& name, int lo, int hi, int def)
    {
        layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { mp::ids[idx], 1 }, name, lo, hi, def));
    };
    auto addC = [&layout] (int idx, const juce::String& name, const juce::StringArray& choices, int def)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { mp::ids[idx], 1 }, name, choices, def));
    };

    juce::StringArray mats;
    for (int i = 0; i < masonry::Engine::numMaterials(); ++i) mats.add (masonry::Engine::materialName (i));
    juce::StringArray notes;
    for (int i = 0; i < masonry::Engine::numSlapNotes(); ++i) notes.add (masonry::Engine::slapNoteName (i));

    const masonry::Params d;   // defaults from the engine header

    addC (mp::Mode,     "Mode", { "Room", "Slapback" }, 0);
    addF (mp::PreDelay, "Pre-delay", 0.0f, 250.0f, 0.1f, d.preDelayMs, "ms");
    addF (mp::Trim,     "Output", -24.0f, 12.0f, 0.1f, 0.0f, "dB");
    addF (mp::LfeSend,  "LFE Send", 0.0f, 1.0f, 0.01f, d.lfeSend, "");
    addB (mp::UseCentre, "Use Centre", true);

    addF (mp::RoomW, "Room Width",  2.0f, 60.0f, 0.01f, d.roomW, "m", 12.0f);
    addF (mp::RoomD, "Room Depth",  2.0f, 60.0f, 0.01f, d.roomD, "m", 12.0f);
    addF (mp::RoomH, "Room Height", 2.0f, 30.0f, 0.01f, d.roomH, "m", 6.0f);
    addF (mp::SrcX, "Source X", 0.0f, 60.0f, 0.01f, d.srcX, "m");
    addF (mp::SrcY, "Source Y", 0.0f, 60.0f, 0.01f, d.srcY, "m");
    addF (mp::SrcZ, "Source Z", 0.0f, 30.0f, 0.01f, d.srcZ, "m");
    addF (mp::LisX, "Listener X", 0.0f, 60.0f, 0.01f, d.lisX, "m");
    addF (mp::LisY, "Listener Y", 0.0f, 60.0f, 0.01f, d.lisY, "m");
    addF (mp::LisZ, "Listener Z", 0.0f, 30.0f, 0.01f, d.lisZ, "m");
    addF (mp::Size,    "Size",     0.25f, 4.0f, 0.01f, d.sizeScale, "x", 1.0f);
    addF (mp::Dist,    "Distance", 0.25f, 4.0f, 0.01f, d.distScale, "x", 1.0f);
    addF (mp::Fade,    "Fade-out", 10.0f, 3000.0f, 1.0f, d.fadeOutMs, "ms", 400.0f);
    addF (mp::Reflect, "Reflect",  0.0f, 200.0f, 1.0f, d.reflectPct, "%");
    addF (mp::Diffuse, "Diffuse",  0.0f, 1.0f, 0.01f, d.diffuse, "");
    addF (mp::Exaggerate, "Exaggerate", 0.0f, 1.0f, 0.01f, d.exaggerate, "");
    addF (mp::Bright,  "Brightness", -100.0f, 100.0f, 1.0f, d.brightness, "");
    addF (mp::Giant,   "Giant",    1.0f, 10.0f, 0.01f, d.giant, "x", 2.0f);
    addI (mp::Seed,    "Seed",     0, 999, d.seed);

    addC (mp::MatW,     "Material West",    mats, d.material[0]);
    addC (mp::MatE,     "Material East",    mats, d.material[1]);
    addC (mp::MatN,     "Material North",   mats, d.material[2]);
    addC (mp::MatS,     "Material South",   mats, d.material[3]);
    addC (mp::MatFloor, "Material Floor",   mats, d.material[4]);
    addC (mp::MatCeil,  "Material Ceiling", mats, d.material[5]);
    addI (mp::MaxOrder, "Max Order", 1, 4, d.maxOrder);
    addB (mp::Physical, "Physical Surfaces", true);
    addB (mp::Stereo,   "Stereo Sources", false);

    addC (mp::Move,   "Move Mode", { "Still", "Line", "Orbit", "Figure-8", "Path" }, 0);
    addF (mp::Speed,  "Move Speed", 0.1f, 40.0f, 0.1f, d.moveSpeed, "m/s", 4.0f);
    addB (mp::Loop,   "Loop", true);
    addF (mp::LineAx, "Line A X", 0.0f, 60.0f, 0.01f, d.lineAx, "m");
    addF (mp::LineAy, "Line A Y", 0.0f, 60.0f, 0.01f, d.lineAy, "m");
    addF (mp::LineBx, "Line B X", 0.0f, 60.0f, 0.01f, d.lineBx, "m");
    addF (mp::LineBy, "Line B Y", 0.0f, 60.0f, 0.01f, d.lineBy, "m");
    addF (mp::Orbit,  "Orbit Radius", 0.1f, 30.0f, 0.01f, d.orbitRadius, "m", 3.0f);
    addF (mp::PathScale, "Path Scale", 0.1f, 1.0f, 0.01f, d.pathScale, "");
    addB (mp::Doppler, "Doppler", false);

    addF (mp::SlapDist,  "Slap Distance", 2.0f, 170.0f, 0.1f, d.slapDistM, "m", 25.0f);
    addB (mp::SlapSync,  "Slap Sync", false);
    addC (mp::SlapNote,  "Slap Note", notes, d.slapNote);
    addF (mp::SlapLevel, "Slap Level", -60.0f, 6.0f, 0.1f, d.slapLevelDb, "dB");
    addF (mp::SlapRepeats, "Slap Repeats", 0.0f, 6.0f, 0.1f, d.slapRepeats, "");
    addF (mp::SlapTone,  "Slap Tone", 1000.0f, 16000.0f, 1.0f, d.slapToneHz, "Hz", 4000.0f);
    addF (mp::SlapWidth, "Slap Width", 0.0f, 1.0f, 0.01f, d.slapWidth, "");
    addB (mp::Slap2On,   "Slap 2nd Wall", false);
    addF (mp::Slap2Dist, "Slap 2nd Distance", 2.0f, 170.0f, 0.1f, d.slap2DistM, "m", 40.0f);
    addF (mp::Slap2Level, "Slap 2nd Level", -60.0f, 6.0f, 0.1f, d.slap2LevelDb, "dB");

    addF (mp::Mix, "Mix", 0.0f, 100.0f, 1.0f, 50.0f, "%");
    addB (mp::Preview, "Headphone Preview", false);
    addC (mp::StereoWet, "Stereo Track", { "Headphones, dry too", "Headphones", "Speakers" }, 1);
    addB (mp::FeedAll, "Hear All Channels", false);
    addF (mp::BassModes, "Bass Modes", 0.0f, 200.0f, 1.0f, 0.0f, "%");
    addF (mp::Character, "Material Character", 0.0f, 100.0f, 1.0f, 100.0f, "%");
    addC (mp::Level, "Room Level", { "As before 1.28", "Normal" }, sk::room::kLevelLower);

    return layout;
}

//==============================================================================
namespace { void currentRoom (const std::array<std::atomic<float>*, mp::Count>& pv, sk::room::RoomData& rd); }

MasonryAudioProcessor::MasonryAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::discreteChannels (8), true)),
      apvts (*this, nullptr, "Masonry", createParameterLayout()),
      engine (std::make_unique<masonry::Engine>())
{
    for (int i = 0; i < mp::Count; ++i)
        pv[(size_t) i] = apvts.getRawParameterValue (mp::ids[i]);
    currentPreset.store (defaultPreset());   // "Default Room": a new instance is that room (a saved state sets its own)

    // a valid View for an editor opened before the first prepareToPlay
    engine->setParams (readParams());
    engine->prepare (44100.0, 512);

    // the live room link: Masonry owns the size, positions, materials and seed; occupancy and openness stay as the others have them
    roomSide = std::make_unique<sk::roomlink::Side> (apvts.state,
        [this] (sk::room::RoomData& rd) { const float o = rd.occupancy, p = rd.openness; currentRoom (pv, rd); rd.occupancy = o; rd.openness = p; },
        [this] (const sk::room::RoomData& rd) { applyRoom (rd, true); });
    roomSide->levelToSay = [this] { return (int) std::lround (raw (mp::Level)); };   // Hollow's After Masonry follows it

    // Summoner Link. Left out: what is set once for the track, and the seed (another room at every step)
    strings = std::make_unique<sk::sa::PuppetStrings> (*this, apvts, "Masonry", mp::ids, mp::Count, std::initializer_list<const char*> { "seed", "useCentre", "stereoSources", "preview", "stereoTrack", "feedAll", "roomLevel" });
}

bool MasonryAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // 7.1 (8 outputs), 5.1 (6 outputs: sides and rears share the surrounds), or stereo
    // (2 outputs: always the headphone preview)
    return sk::sa::layoutOk (layouts, 1, numOut);
}

masonry::Params MasonryAudioProcessor::readParams (bool audio) const
{
    masonry::Params p;
    auto f = [this, audio] (int i) { return audio ? now (i) : raw (i); };
    auto n = [&f] (int i) { return (int) std::lround (f (i)); };

    p.mode = n (mp::Mode);
    p.preDelayMs = f (mp::PreDelay);
    p.trimDb = 0.0f;                 // the output trim is applied here, to dry and reflections together
    p.lfeSend = f (mp::LfeSend);
    p.useCentre = n (mp::UseCentre);
    p.roomW = f (mp::RoomW); p.roomD = f (mp::RoomD); p.roomH = f (mp::RoomH);
    p.srcX = f (mp::SrcX); p.srcY = f (mp::SrcY); p.srcZ = f (mp::SrcZ);
    p.lisX = f (mp::LisX); p.lisY = f (mp::LisY); p.lisZ = f (mp::LisZ);
    p.sizeScale = f (mp::Size); p.distScale = f (mp::Dist);
    p.fadeOutMs = f (mp::Fade); p.reflectPct = f (mp::Reflect); p.diffuse = f (mp::Diffuse);
    p.exaggerate = f (mp::Exaggerate); p.brightness = f (mp::Bright); p.giant = f (mp::Giant);
    p.seed = n (mp::Seed);
    p.material[0] = n (mp::MatW); p.material[1] = n (mp::MatE); p.material[2] = n (mp::MatN);
    p.material[3] = n (mp::MatS); p.material[4] = n (mp::MatFloor); p.material[5] = n (mp::MatCeil);
    p.maxOrder = n (mp::MaxOrder);
    p.physical = n (mp::Physical);
    p.bassModes = f (mp::BassModes) * 0.01f;
    p.character = f (mp::Character) * 0.01f;
    p.roomLevel = sk::room::roomLevelGain (n (mp::Level));
    p.stereoSources = n (mp::Stereo);
    p.moveMode = n (mp::Move); p.moveSpeed = f (mp::Speed); p.moveLoop = n (mp::Loop);
    p.lineAx = f (mp::LineAx); p.lineAy = f (mp::LineAy); p.lineBx = f (mp::LineBx); p.lineBy = f (mp::LineBy);
    p.orbitRadius = f (mp::Orbit); p.pathScale = f (mp::PathScale); p.doppler = n (mp::Doppler);
    p.slapDistM = f (mp::SlapDist); p.slapSync = n (mp::SlapSync); p.slapNote = n (mp::SlapNote);
    p.slapLevelDb = f (mp::SlapLevel); p.slapRepeats = f (mp::SlapRepeats); p.slapToneHz = f (mp::SlapTone);
    p.slapWidth = f (mp::SlapWidth);
    p.slap2On = n (mp::Slap2On); p.slap2DistM = f (mp::Slap2Dist); p.slap2LevelDb = f (mp::Slap2Level);
    return p;
}

void MasonryAudioProcessor::prepareToPlay (double sampleRate, int)
{
    fs = sampleRate > 0.0 ? sampleRate : 44100.0;

    engine->setParams (readParams());
    engine->prepare (fs, chunk);

    outStage.softCeiling = true;   // 2026-12-14 audit: the wet tail can pass 0 dBFS
    outStage.prepare (fs, raw (mp::Mix), raw (mp::Trim));
}

void MasonryAudioProcessor::processInner (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
    const bool stereoIn = numIn >= 2;
    const bool preview  = outCh == 2 ? now (mp::StereoWet) < 0.5f : now (mp::Preview) > 0.5f;

    // transport (tempo for the synced echo; restarts the movement when playback starts)
    {
        const auto t = sk::sa::readTransport (getPlayHead(), bpm.load());
        bpm.store (t.bpm);
        engine->setTransport (t.bpm, t.playing);
    }
    engine->setParams (readParams (true));

    // a stereo track: the dry sound stays as it is, unless the old way (all of it through the headphone model) is chosen
    outStage.stereoMode = (int) std::lround (now (mp::StereoWet));
    outStage.setTargets (now (mp::Mix), now (mp::Trim));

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
            inR[n] = stereoIn && ch[1] != nullptr ? ch[1][s0 + n] : inL[n];
        }
        // the track's other channels (a 5.1 or 7.1 track): they stay in the track as dry sound, and the room hears them if asked to
        const float* all[numOut] = {};
        for (int c = 0; c < nIn; ++c) { std::copy (ch[c] + s0, ch[c] + s0 + len, inAll[c]); all[c] = inAll[c]; }
        const float* feedL = inL; const float* feedR = inR;
        if (nIn > 2 && now (mp::FeedAll) > 0.5f)
        {
            for (int n = 0; n < len; ++n) sk::sa::foldInput (all, nIn, n, fold[0][n], fold[1][n]);
            feedL = fold[0]; feedR = fold[1];
        }

        float* eo[numOut];
        for (int c = 0; c < numOut; ++c) eo[c] = eOut[c];
        engine->process (feedL, stereoIn ? feedR : nullptr, eo, len);

        outStage.render (eo, inL, inR, stereoIn ? 1.0f : 0.7071f, ch, outCh, preview, s0, len, nIn > 2 ? all : nullptr, nIn);   // (a mono track's dry goes to L and R at -3 dB, as in Hollow)
    }
    strings->end (buffer, fs);
}

//==============================================================================
// Room link (shared with Hollow)
namespace
{
    // the current room as sk::room::RoomData (occupancy / openness stay 0)
    void currentRoom (const std::array<std::atomic<float>*, mp::Count>& pv, sk::room::RoomData& rd)
    {
        auto f = [&pv] (int i) { return pv[(size_t) i]->load(); };
        auto n = [&f] (int i) { return (int) std::lround (f (i)); };
        rd.w = f (mp::RoomW); rd.d = f (mp::RoomD); rd.h = f (mp::RoomH);
        rd.srcX = f (mp::SrcX); rd.srcY = f (mp::SrcY); rd.srcZ = f (mp::SrcZ);
        rd.lisX = f (mp::LisX); rd.lisY = f (mp::LisY); rd.lisZ = f (mp::LisZ);
        rd.sizeScale = f (mp::Size); rd.distScale = f (mp::Dist); rd.seed = n (mp::Seed);
        rd.material[0] = n (mp::MatW); rd.material[1] = n (mp::MatE); rd.material[2] = n (mp::MatN);
        rd.material[3] = n (mp::MatS); rd.material[4] = n (mp::MatFloor); rd.material[5] = n (mp::MatCeil);
        rd.occupancy = 0.0f; rd.openness = 0.0f;
        sk::room::clamp (rd);
    }
}

juce::String MasonryAudioProcessor::roomToText() const
{
    sk::room::RoomData rd;
    currentRoom (pv, rd);
    return juce::String (sk::room::toText (rd));
}

bool MasonryAudioProcessor::applyRoomText (const juce::String& text)
{
    // start from the current room, so keys missing in the file keep their value
    sk::room::RoomData rd;
    currentRoom (pv, rd);
    if (! sk::room::fromText (text.toStdString(), rd))
        return false;
    applyRoom (rd, false);
    return true;
}

void MasonryAudioProcessor::applyRoom (const sk::room::RoomData& rd, bool quiet)
{
    const struct { int idx; float v; } set[] = {
        { mp::RoomW, rd.w }, { mp::RoomD, rd.d }, { mp::RoomH, rd.h },
        { mp::SrcX, rd.srcX }, { mp::SrcY, rd.srcY }, { mp::SrcZ, rd.srcZ },
        { mp::LisX, rd.lisX }, { mp::LisY, rd.lisY }, { mp::LisZ, rd.lisZ },
        { mp::Size, rd.sizeScale }, { mp::Dist, rd.distScale }, { mp::Seed, (float) juce::jlimit (0, 999, rd.seed) },
        { mp::MatW, (float) rd.material[0] }, { mp::MatE, (float) rd.material[1] }, { mp::MatN, (float) rd.material[2] },
        { mp::MatS, (float) rd.material[3] }, { mp::MatFloor, (float) rd.material[4] }, { mp::MatCeil, (float) rd.material[5] } };

    std::vector<std::pair<juce::RangedAudioParameter*, float>> changes;
    for (auto& c : set)
        changes.push_back ({ param (c.idx), c.v });
    if (quiet) sk::sa::applyQuiet (undoParams(), editorState, changes);
    else       sk::sa::applyAsOneUndo (undoParams(), editorState, changes);   // one gesture group, exactly one undo step
}

//==============================================================================
juce::AudioProcessorEditor* MasonryAudioProcessor::createEditor()
{
    auto* w = new sk::extra::ScaledWindow (*this, std::make_unique<MasonryAudioProcessorEditor> (*this),
                                           MasonryAudioProcessorEditor::designW, MasonryAudioProcessorEditor::designH, editorState.uiScale);
    w->softwareRenderer = false;   // 1.12.5: the host's own renderer, as before 2026-11-20 (the window lagged the whole DAW on the software one)
    return w;
}

void MasonryAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    sk::sa::saveState (apvts, editorState, currentPreset.load(), destData);
}

void MasonryAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const int p = sk::sa::loadState (apvts, editorState, data, sizeInBytes, presetCount());
    if (p < 0) return;
    currentPreset.store (p);
    if (! sk::sa::stateHasParam (data, sizeInBytes, mp::ids[mp::StereoWet]))   // a session from before it existed keeps its sound on a stereo track
        if (auto* q = param (mp::StereoWet)) q->setValueNotifyingHost (0.0f);
    if (! sk::sa::stateHasParam (data, sizeInBytes, mp::ids[mp::Character]))   // and one from before the game materials keeps the measured ones
        if (auto* q = param (mp::Character)) q->setValueNotifyingHost (0.0f);
    if (! sk::sa::stateHasParam (data, sizeInBytes, mp::ids[mp::Level]))   // and one from before the quieter Room keeps its level
        if (auto* q = param (mp::Level)) q->setValueNotifyingHost (0.0f);
}

SK_STANDALONE_ENTRY (MasonryAudioProcessor)
