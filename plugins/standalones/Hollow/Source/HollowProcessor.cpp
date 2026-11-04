#include "HollowProcessor.h"
#include "HollowEditor.h"
#include "SkRoom.h"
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
        hp::Axis, hp::LowDecay, hp::HighDecay, hp::PreDelay, hp::Onset, hp::TailLevel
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
        v[hp::PreDelay] = p.preDelayMs; v[hp::Onset] = p.onsetMs; v[hp::TailLevel] = p.tailLevelDb;
    }

    const std::vector<Preset>& presets()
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
            return L;
        }();
        return list;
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
    for (int i : { (int) hp::Trim, (int) hp::LfeSend, (int) hp::StereoIn }) ids.add (hp::ids[i]);
    return { apvts, ids };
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
    if (id == "srcX" || id == "srcY" || id == "srcZ") return "Where the sound is, in metres. The tail does not use it; it is kept so the room can be shared with Masonry.";
    if (id == "lisX" || id == "lisY" || id == "lisZ") return "Where you listen, in metres. The tail does not use it; it is kept so the room can be shared with Masonry.";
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
    if (id == "doorway")     return "How wide the doorway between the two rooms is. 0 is a closed wall (the rooms do not talk to each other), 1 is a wide arch.";
    if (id == "chamberLevelDb") return "How loudly the second room is heard directly, in dB. At the bottom you only hear it through the main room.";
    if (id == "axisAmount")  return "ANISOTROPY: how much the room's shape matters. 0 is a perfectly even, diffuse room. Higher, each direction rings on its own: a long corridor rings front and back, a wide room rings left and right, a tall tower rings high and low. The X, Y, Z numbers show the share of each direction.";
    if (id == "lowDecayMult") return "Makes the lows (below 250 Hz) ring longer (above 1) or shorter (below 1) than the walls say.";
    if (id == "highDecayMult") return "Makes the highs (above 4 kHz) ring longer (above 1) or shorter (below 1) than the walls say.";
    if (id == "preDelayMs")  return "Time before the tail starts, in ms. A longer pre-delay keeps the dry sound clear of the tail.";
    if (id == "onsetMs")     return "How long the tail takes to build up after the pre-delay, in ms. 0 starts at once; a long onset swells in.";
    if (id == "stereoIn")    return "Off: left and right are mixed into one source feeding the tail. On: left and right feed different parts of the tail, which keeps a wide stereo image.";
    if (id == "tailLevelDb") return "Level of the tail (the main room and the second room together), in dB. At the bottom it is off.";
    if (id == "lfeSend")     return "Share of the low end of the tail sent to the LFE channel. 0 keeps the LFE silent.";
    if (id == "trimDb")      return "Overall output level (dry and tail together).";
    if (id == "mix")         return "Balance between the dry sound and the tail. At 50% both are at their natural level; above, the dry sound fades out; 100% is the tail only (for a send).";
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
    addF (hp::PreDelay, "Pre-delay", 0.0f, 500.0f, 0.1f, d.preDelayMs, "ms", 60.0f);
    addF (hp::Onset, "Onset", 0.0f, 300.0f, 0.1f, d.onsetMs, "ms", 60.0f);
    addB (hp::StereoIn, "Stereo Input", d.stereoIn != 0);

    addF (hp::TailLevel, "Tail Level", -60.0f, 12.0f, 0.1f, d.tailLevelDb, "dB");
    addF (hp::LfeSend, "LFE Send", 0.0f, 1.0f, 0.01f, d.lfeSend, "");
    addF (hp::Trim, "Output", -24.0f, 12.0f, 0.1f, 0.0f, "dB");

    addF (hp::Mix, "Mix", 0.0f, 100.0f, 1.0f, 35.0f, "%");
    addB (hp::Preview, "Headphone Preview", false);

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

    // a valid View for an editor opened before the first prepareToPlay (like Masonry)
    engine->setParams (readParams());
    engine->prepare (44100.0, chunk);
}

bool HollowAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // 7.1 (8 outputs), 5.1 (6 outputs: sides and rears share the surrounds), or stereo
    // (2 outputs: always the headphone preview). The input can be mono up to 8 channels (L and R are used).
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    const int o = out.size();
    return (o == numOut || o == 6 || o == 2) && in.size() >= 1 && in.size() <= numOut;
}

hollow::Params HollowAudioProcessor::readParams() const
{
    hollow::Params p;
    auto f = [this] (int i) { return pv[(size_t) i]->load(); };
    auto n = [&f] (int i) { return (int) std::lround (f (i)); };

    p.roomW = f (hp::RoomW); p.roomD = f (hp::RoomD); p.roomH = f (hp::RoomH);
    p.srcX = f (hp::SrcX); p.srcY = f (hp::SrcY); p.srcZ = f (hp::SrcZ);
    p.lisX = f (hp::LisX); p.lisY = f (hp::LisY); p.lisZ = f (hp::LisZ);
    p.sizeScale = f (hp::Size); p.seed = n (hp::Seed);
    p.material[0] = n (hp::MatW); p.material[1] = n (hp::MatE); p.material[2] = n (hp::MatN);
    p.material[3] = n (hp::MatS); p.material[4] = n (hp::MatFloor); p.material[5] = n (hp::MatCeil);
    p.occupancy = f (hp::Occupancy); p.openness = f (hp::Openness);
    p.openSpeed = f (hp::OpenSpeed); p.outsideType = n (hp::OutsideType); p.outsideLevelDb = f (hp::OutsideLevel);
    p.chamberOn = n (hp::ChamberOn); p.chamberSize = f (hp::ChamberSize); p.chamberMaterial = n (hp::ChamberMat);
    p.chamberDecay = f (hp::ChamberDecay); p.doorway = f (hp::Doorway); p.chamberLevelDb = f (hp::ChamberLevel);
    p.axisAmount = f (hp::Axis); p.lowDecayMult = f (hp::LowDecay); p.highDecayMult = f (hp::HighDecay);
    p.preDelayMs = f (hp::PreDelay); p.onsetMs = f (hp::Onset); p.stereoIn = n (hp::StereoIn);
    p.tailLevelDb = f (hp::TailLevel); p.lfeSend = f (hp::LfeSend);
    p.trimDb = 0.0f;   // the output trim is applied here, to dry and tail together
    return p;
}

void HollowAudioProcessor::prepareToPlay (double sampleRate, int)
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
    engine->prepare (fs, chunk);   // allocates: only here

    auto init = [this] (juce::SmoothedValue<float>& s, float v)
    {
        s.reset (fs, 0.02);
        s.setCurrentAndTargetValue (v);
    };
    const float m = raw (hp::Mix) * 0.01f;
    init (smWet, std::min (1.0f, 2.0f * m));
    init (smDry, std::min (1.0f, 2.0f * (1.0f - m)));
    init (smOut, juce::Decibels::decibelsToGain (raw (hp::Trim)));
}

void HollowAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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

    const bool stereoInput = numIn >= 2;
    const bool preview     = outCh == 2 || raw (hp::Preview) > 0.5f;

    engine->setParams (readParams());   // once per block, audio thread

    const float mixV = raw (hp::Mix) * 0.01f;
    smWet.setTargetValue (std::min (1.0f, 2.0f * mixV));
    smDry.setTargetValue (std::min (1.0f, 2.0f * (1.0f - mixV)));
    smOut.setTargetValue (juce::Decibels::decibelsToGain (raw (hp::Trim)));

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
            inR[n] = stereoInput && ch[1] != nullptr ? ch[1][s0 + n] : inL[n];
        }

        float* eo[numOut];
        for (int c = 0; c < numOut; ++c) eo[c] = eOut[c];
        engine->process (inL, stereoInput ? inR : nullptr, eo, len);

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
// Room link
juce::String HollowAudioProcessor::roomToText() const
{
    sk::room::RoomData rd;
    readParams().toRoom (rd);
    return juce::String (sk::room::toText (rd));
}

bool HollowAudioProcessor::applyRoomText (const juce::String& text)
{
    // start from the current room, so keys missing in the file keep their value
    sk::room::RoomData rd;
    readParams().toRoom (rd);
    if (! sk::room::fromText (text.toStdString(), rd))
        return false;
    const hollow::Params q = hollow::Params::fromRoom (rd);

    const struct { int idx; float v; } set[] = {
        { hp::RoomW, q.roomW }, { hp::RoomD, q.roomD }, { hp::RoomH, q.roomH },
        { hp::SrcX, q.srcX }, { hp::SrcY, q.srcY }, { hp::SrcZ, q.srcZ },
        { hp::LisX, q.lisX }, { hp::LisY, q.lisY }, { hp::LisZ, q.lisZ },
        { hp::Size, q.sizeScale }, { hp::Seed, (float) juce::jlimit (0, 999, q.seed) },
        { hp::MatW, (float) q.material[0] }, { hp::MatE, (float) q.material[1] }, { hp::MatN, (float) q.material[2] },
        { hp::MatS, (float) q.material[3] }, { hp::MatFloor, (float) q.material[4] }, { hp::MatCeil, (float) q.material[5] },
        { hp::Occupancy, q.occupancy }, { hp::Openness, q.openness } };

    const auto ps = undoParams();
    const auto before = ps.values();

    // one gesture group: begin all, set all, end all
    std::vector<juce::RangedAudioParameter*> ps2;
    for (auto& s : set)
        if (auto* p = param (s.idx)) ps2.push_back (p);
    for (auto* p : ps2) p->beginChangeGesture();
    for (auto& s : set)
        if (auto* p = param (s.idx)) p->setValueNotifyingHost (p->convertTo0to1 (s.v));
    for (auto* p : ps2) p->endChangeGesture();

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
juce::AudioProcessorEditor* HollowAudioProcessor::createEditor()
{
    return new sk::extra::ScaledWindow (*this, std::make_unique<HollowAudioProcessorEditor> (*this),
                                        HollowAudioProcessorEditor::designW, HollowAudioProcessorEditor::designH, editorState.uiScale);
}

void HollowAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    apvts.state.setProperty ("preset", currentPreset.load(), nullptr);
    auto state = apvts.copyState();
    editorState.save (state);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void HollowAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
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
    return new HollowAudioProcessor();
}
