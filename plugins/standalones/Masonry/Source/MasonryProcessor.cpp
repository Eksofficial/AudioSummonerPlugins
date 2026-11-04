#include "MasonryProcessor.h"
#include "MasonryEditor.h"
#include "SummonerKit/SkRoom.h"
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
        mp::Slap2On, mp::Slap2Dist, mp::Slap2Level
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
        return v;
    }

    const std::vector<Preset>& presets()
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

            room ("Stone Corridor", 3.0f, 22.0f, 3.5f, 1.5f, 6.0f, 1.5f, 12.0f,
                  MatStone, MatStone, MatStone, MatStone, MatFlagstone, MatVaultedStone, 600.f, 100.f, 0.25f, 11, 0.f);
            room ("Crypt", 6.0f, 10.0f, 3.0f, 3.0f, 2.5f, 3.0f, 7.0f,
                  MatVaultedStone, MatVaultedStone, MatVaultedStone, MatVaultedStone, MatFlagstone, MatVaultedStone, 900.f, 110.f, 0.4f, 7, 6.f);
            room ("Courtyard", 20.0f, 24.0f, 12.0f, 10.0f, 8.0f, 10.0f, 17.0f,
                  MatStone, MatStone, MatStone, MatStone, MatFlagstone, MatOpenAir, 500.f, 90.f, 0.35f, 4, 0.f);
            room ("Tavern", 9.0f, 7.0f, 3.0f, 4.5f, 2.5f, 4.5f, 5.0f,
                  MatWood, MatWood, MatPlaster, MatTapestry, MatWood, MatWood, 220.f, 95.f, 0.5f, 9, 0.f);
            room ("Cellar", 5.0f, 6.0f, 2.4f, 2.5f, 1.8f, 2.5f, 4.4f,
                  MatStone, MatStone, MatStone, MatStone, MatEarth, MatWood, 250.f, 100.f, 0.3f, 13, 0.f);
            room ("Throne Hall", 18.0f, 40.0f, 14.0f, 9.0f, 6.0f, 9.0f, 30.0f,
                  MatStone, MatStone, MatTapestry, MatStone, MatFlagstone, MatVaultedStone, 1200.f, 105.f, 0.35f, 3, 12.f);
            room ("Cave Mouth", 14.0f, 22.0f, 8.0f, 7.0f, 8.0f, 7.0f, 17.0f,
                  MatStone, MatStone, MatStone, MatOpenAir, MatEarth, MatStone, 800.f, 100.f, 0.6f, 21, 0.f);
            room ("Wooden Hut", 5.0f, 4.0f, 2.6f, 2.5f, 1.2f, 2.5f, 3.0f,
                  MatWood, MatWood, MatWood, MatWood, MatWood, MatWood, 150.f, 100.f, 0.3f, 2, 0.f);
            room ("Glass Atrium", 16.0f, 16.0f, 10.0f, 8.0f, 4.0f, 8.0f, 11.0f,
                  MatGlass, MatGlass, MatGlass, MatGlass, MatFlagstone, MatGlass, 700.f, 110.f, 0.2f, 5, 0.f);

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
            return L;
        }();
        return list;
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
    return { apvts, ids };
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
        "Materials: Stone (hard, bright, loses a little level). Wood (warmer, darker). Plaster (smooth, slightly dull). "
        "Tapestry (soft: absorbs most of the level and all the highs). Glass (very bright and reflective). Flagstone (hard floor, a touch darker than stone). "
        "Vaulted stone (the most reflective, a darker ring). Open air (reflects nothing: no echo from that surface). "
        "Carpet (soaks up almost everything above the low mids). Metal (the brightest and loudest reflections). "
        "Earth (soft ground, dark). Water (bright, almost like glass).";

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
    if (id == "fadeOutMs")   return "How long the reflections last. The first half is at full level, then they taper to nothing at this time (counted after the direct sound).";
    if (id == "reflectPct")  return "Level of all reflections against the direct sound. 100% is the physical level of the room.";
    if (id == "diffuse")     return "Roughens the walls: each reflection gets a small random delay and level change, and the first ones get extra small echoes. 0 is a perfect, mathematical room.";
    if (id == "seed")        return "Picks the random layout of the roughness. The same number always sounds the same. 0 is the exact geometry, with no random changes at all; any other number also nudges each wall by up to 1.5%.";
    if (id == "matW")        return "Material of the west wall (left of the plan). " + materials;
    if (id == "matE")        return "Material of the east wall (right of the plan). " + materials;
    if (id == "matN")        return "Material of the north wall (top of the plan, in front of you). " + materials;
    if (id == "matS")        return "Material of the south wall (bottom of the plan, behind you). " + materials;
    if (id == "matFloor")    return "Material of the floor. " + materials;
    if (id == "matCeil")     return "Material of the ceiling. " + materials;
    if (id == "maxOrder")    return "How many bounces are followed: 1 is the walls only, 2 and 3 add reflections that bounce off two and three surfaces.";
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
    if (id == "mix")         return "Balance between the dry sound and the reflections. At 50% both are at their natural level; above, the dry sound fades out; 100% is reflections only (for a send).";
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
    addI (mp::Seed,    "Seed",     0, 999, d.seed);

    addC (mp::MatW,     "Material West",    mats, d.material[0]);
    addC (mp::MatE,     "Material East",    mats, d.material[1]);
    addC (mp::MatN,     "Material North",   mats, d.material[2]);
    addC (mp::MatS,     "Material South",   mats, d.material[3]);
    addC (mp::MatFloor, "Material Floor",   mats, d.material[4]);
    addC (mp::MatCeil,  "Material Ceiling", mats, d.material[5]);
    addI (mp::MaxOrder, "Max Order", 1, 3, d.maxOrder);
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

    return layout;
}

//==============================================================================
MasonryAudioProcessor::MasonryAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::discreteChannels (8), true)),
      apvts (*this, nullptr, "Masonry", createParameterLayout()),
      engine (std::make_unique<masonry::Engine>())
{
    for (int i = 0; i < mp::Count; ++i)
        pv[(size_t) i] = apvts.getRawParameterValue (mp::ids[i]);

    // a valid View for an editor opened before the first prepareToPlay
    engine->setParams (readParams());
    engine->prepare (44100.0, 512);
}

bool MasonryAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // 7.1 (8 outputs), 5.1 (6 outputs: sides and rears share the surrounds), or stereo
    // (2 outputs: always the headphone preview). The input can be mono up to 8 channels.
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    const int o = out.size();
    return (o == numOut || o == 6 || o == 2) && in.size() >= 1 && in.size() <= numOut;
}

masonry::Params MasonryAudioProcessor::readParams() const
{
    masonry::Params p;
    auto f = [this] (int i) { return pv[(size_t) i]->load(); };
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
    p.seed = n (mp::Seed);
    p.material[0] = n (mp::MatW); p.material[1] = n (mp::MatE); p.material[2] = n (mp::MatN);
    p.material[3] = n (mp::MatS); p.material[4] = n (mp::MatFloor); p.material[5] = n (mp::MatCeil);
    p.maxOrder = n (mp::MaxOrder);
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

    // headphone preview: each speaker where it stands, 2 m away (order L R C LFE Lb Rb Ls Rs)
    const double az[numOut] = { -30.0, 30.0, 0.0, 0.0, -150.0, 150.0, -90.0, 90.0 };
    for (int i = 0; i < numOut; ++i)
    {
        binObj[(size_t) i].prepare (fs);
        binObj[(size_t) i].set (az[i] * juce::MathConstants<double>::pi / 180.0, 0.0, 2.0);
    }

    engine->setParams (readParams());
    engine->prepare (fs, chunk);

    auto init = [this] (juce::SmoothedValue<float>& s, float v)
    {
        s.reset (fs, 0.02);
        s.setCurrentAndTargetValue (v);
    };
    const float m = raw (mp::Mix) * 0.01f;
    init (smWet, std::min (1.0f, 2.0f * m));
    init (smDry, std::min (1.0f, 2.0f * (1.0f - m)));
    init (smOut, juce::Decibels::decibelsToGain (raw (mp::Trim)));
}

void MasonryAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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

    const bool stereoIn = numIn >= 2;
    const bool preview  = outCh == 2 || raw (mp::Preview) > 0.5f;

    // transport (tempo for the synced echo; restarts the movement when playback starts)
    {
        double b = bpm.load();
        bool playing = false;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                if (auto t = pos->getBpm()) b = *t;
                playing = pos->getIsPlaying();
            }
        bpm.store (b);
        engine->setTransport (b, playing);
    }
    engine->setParams (readParams());

    const float mixV = raw (mp::Mix) * 0.01f;
    smWet.setTargetValue (std::min (1.0f, 2.0f * mixV));
    smDry.setTargetValue (std::min (1.0f, 2.0f * (1.0f - mixV)));
    smOut.setTargetValue (juce::Decibels::decibelsToGain (raw (mp::Trim)));

    float* ch[numOut] = {};
    for (int i = 0; i < juce::jmin (numOut, buffer.getNumChannels()); ++i)
        ch[i] = buffer.getWritePointer (i);

    for (int s0 = 0; s0 < numSamples; s0 += chunk)
    {
        const int len = juce::jmin (chunk, numSamples - s0);

        // inputs first: the output channels share the buffer
        for (int n = 0; n < len; ++n)
        {
            inL[n] = ch[0][s0 + n];
            inR[n] = stereoIn && ch[1] != nullptr ? ch[1][s0 + n] : inL[n];
        }

        float* eo[numOut];
        for (int c = 0; c < numOut; ++c) eo[c] = eOut[c];
        engine->process (inL, stereoIn ? inR : nullptr, eo, len);

        for (int n = 0; n < len; ++n)
        {
            const float wet = smWet.getNextValue(), dry = smDry.getNextValue(), og = smOut.getNextValue();

            // engine order L R C LFE Ls Rs Lsr Rsr -> processor order L R C LFE Lb Rb Ls Rs (rears -> Lb Rb, sides -> Ls Rs)
            float y[numOut] = { eOut[0][n], eOut[1][n], eOut[2][n], eOut[3][n],
                                eOut[6][n], eOut[7][n], eOut[4][n], eOut[5][n] };
            for (int i = 0; i < numOut; ++i) y[i] *= wet;
            y[0] += dry * inL[n];   // dry: the stereo input to the front L / R
            y[1] += dry * inR[n];
            for (int i = 0; i < numOut; ++i) y[i] *= og;

            const int o = s0 + n;
            if (preview)
            {
                double l = 0.0, r = 0.0;
                for (int i = 0; i < numOut; ++i)
                {
                    if (i == 3) { l += y[i] * 0.7071; r += y[i] * 0.7071; continue; }   // LFE: both ears
                    binObj[(size_t) i].process ((double) y[i], 1.0, l, r);
                }
                ch[0][o] = (float) (l * 0.5);
                ch[1][o] = (float) (r * 0.5);
                for (int c = 2; c < outCh; ++c) ch[c][o] = 0.0f;
            }
            else if (outCh == 6)
            {
                // 5.1: L R C LFE Ls Rs, the sides and rears share the surrounds
                ch[0][o] = y[0]; ch[1][o] = y[1]; ch[2][o] = y[2]; ch[3][o] = y[3];
                ch[4][o] = (y[6] + y[4]) * 0.7071f;
                ch[5][o] = (y[7] + y[5]) * 0.7071f;
            }
            else
                for (int i = 0; i < numOut; ++i) ch[i][o] = y[i];
        }
    }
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
        rd.sizeScale = f (mp::Size); rd.seed = n (mp::Seed);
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

    const struct { int idx; float v; } set[] = {
        { mp::RoomW, rd.w }, { mp::RoomD, rd.d }, { mp::RoomH, rd.h },
        { mp::SrcX, rd.srcX }, { mp::SrcY, rd.srcY }, { mp::SrcZ, rd.srcZ },
        { mp::LisX, rd.lisX }, { mp::LisY, rd.lisY }, { mp::LisZ, rd.lisZ },
        { mp::Size, rd.sizeScale }, { mp::Seed, (float) juce::jlimit (0, 999, rd.seed) },
        { mp::MatW, (float) rd.material[0] }, { mp::MatE, (float) rd.material[1] }, { mp::MatN, (float) rd.material[2] },
        { mp::MatS, (float) rd.material[3] }, { mp::MatFloor, (float) rd.material[4] }, { mp::MatCeil, (float) rd.material[5] } };

    const auto ps = undoParams();
    const auto before = ps.values();

    // one gesture group: begin all, set all, end all
    std::vector<juce::RangedAudioParameter*> touched;
    for (auto& s : set)
        if (auto* p = param (s.idx)) touched.push_back (p);
    for (auto* p : touched) p->beginChangeGesture();
    for (auto& s : set)
        if (auto* p = param (s.idx)) p->setValueNotifyingHost (p->convertTo0to1 (s.v));
    for (auto* p : touched) p->endChangeGesture();

    // exactly one undo step for the whole room
    const auto after = ps.values();
    if (after != before)
    {
        editorState.undoStack.push_back (before);
        if (editorState.undoStack.size() > 100) editorState.undoStack.erase (editorState.undoStack.begin());
        editorState.redoStack.clear();
        editorState.undoSnap = after;
    }
    return true;
}

//==============================================================================
juce::AudioProcessorEditor* MasonryAudioProcessor::createEditor()
{
    return new sk::extra::ScaledWindow (*this, std::make_unique<MasonryAudioProcessorEditor> (*this),
                                        MasonryAudioProcessorEditor::designW, MasonryAudioProcessorEditor::designH, editorState.uiScale);
}

void MasonryAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    apvts.state.setProperty ("preset", currentPreset.load(), nullptr);
    auto state = apvts.copyState();
    editorState.save (state);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void MasonryAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));

    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        editorState.load (tree);
        apvts.replaceState (tree);
        currentPreset.store (juce::jlimit (0, presetCount() - 1, (int) apvts.state.getProperty ("preset", 0)));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MasonryAudioProcessor();
}
