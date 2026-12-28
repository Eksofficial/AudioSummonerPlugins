#include "PanProcessor.h"
#include "PanFlyby.h"
#include "PanEditor.h"
#include <cmath>
#include <algorithm>
#include <vector>

// Output order (WAV / FFmpeg 7.1): L R C LFE Lb Rb Ls Rs
const char* PanAudioProcessor::channelNames[PanAudioProcessor::numOut] =
    { "L", "R", "C", "LFE", "Lb", "Rb", "Ls", "Rs" };

//==============================================================================
// Factory presets. A preset sets the placement, distance-law and motion parameters
// (everything except Mix, Output (trim), LFE send, Centre on/off and the Headphone preview).
namespace
{
    using pan71::Params;
    using namespace pan71;

    struct Preset { const char* name; Params p; };

    // the parameters a factory preset sets, in the order of presetValues()
    constexpr int presetIdx[] = {
        pp::Angle, pp::Dist, pp::DistMaxM, pp::Spread, pp::Focus, pp::Width,
        pp::Rolloff, pp::RefDistM, pp::FloorDb, pp::Air, pp::DelayOn, pp::Doppler, pp::DistSpreadOn, pp::DistSpread,
        pp::Mode, pp::Speed, pp::OrbitDir, pp::Sync, pp::SyncBeats, pp::Loop, pp::Phase, pp::RestartOnPlay,
        pp::PathA, pp::PathB, pp::Fig8Angle, pp::Fig8Dist, pp::WanderAmount, pp::WanderRate, pp::Seed,
        pp::CloseBright, pp::CloseM, pp::RearDark, pp::HardOut, pp::KeepLR
    };
    constexpr int numPresetIdx = (int) (sizeof (presetIdx) / sizeof (presetIdx[0]));

    std::vector<float> presetValues (const Params& p)
    {
        std::vector<float> v;
        v.reserve ((size_t) numPresetIdx);
        auto add = [&v] (float x) { v.push_back (x); };
        add (p.angle); add (p.dist); add (p.distMaxM); add (p.spread); add (p.focus); add (p.width);
        add (p.rolloff); add (p.refDistM); add (p.floorDb); add (p.air);
        add ((float) p.delayOn); add ((float) p.doppler); add ((float) p.distSpreadOn); add (p.distSpread);
        add ((float) p.mode); add (p.speed); add (p.orbitDir > 0 ? 0.0f : 1.0f); add ((float) p.sync); add (p.syncBeats);
        add ((float) p.loop); add (p.phase); add ((float) p.restartOnPlay);
        add (p.pathA); add (p.pathB); add (p.fig8Angle); add (p.fig8Dist); add (p.wanderAmount); add (p.wanderRate); add ((float) p.seed);
        add (p.closeBright); add (p.closeM); add (p.rearDark); add ((float) p.hardOut); add ((float) p.keepLR);
        return v;
    }

    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> list = []
        {
            std::vector<Preset> L;
            // a new preset starts from the plugin defaults (distance 0.3, not the engine's 0)
            auto make = [&L] (const char* name) -> Params&
            {
                Params p;
                p.dist = pp::defaultDist;
                L.push_back ({ name, p });
                return L.back().p;
            };

            { auto& p = make ("Front Centre"); p.angle = 0.0f; p.dist = 0.3f;
              p.width = 70.0f; p.closeBright = 0.2f; }
            { auto& p = make ("Behind You"); p.angle = 180.0f; p.dist = 0.25f; p.spread = 0.05f;
              p.rearDark = 0.25f; p.keepLR = 1; p.closeBright = 0.2f; }
            { auto& p = make ("Slow Orbit");
              p.mode = ModeOrbit; p.dist = 0.45f; p.speed = 20.0f; p.orbitDir = 1; p.spread = 0.1f;
              p.distSpreadOn = 1; p.distSpread = 0.4f; p.rearDark = 0.15f; p.closeBright = 0.3f; }
            { auto& p = make ("Fast Orbit");
              p.mode = ModeOrbit; p.dist = 0.4f; p.speed = 240.0f; p.orbitDir = 1; p.spread = 0.15f;
              p.distSpreadOn = 1; p.closeBright = 0.2f; p.restartOnPlay = 1; }
            { auto& p = make ("Fly-by Left to Right");
              p.mode = ModeLine; p.angle = 0.0f; p.pathA = -80.0f; p.pathB = 80.0f; p.speed = 50.0f; p.loop = 0;
              p.restartOnPlay = 1; p.dist = 0.7f; p.distMaxM = 40.0f; p.rolloff = 6.0f; p.air = 1.0f;
              p.delayOn = 1; p.doppler = 1;
              p.floorDb = -48.0f; p.closeBright = 0.4f; p.closeM = 4.0f; p.distSpreadOn = 1; p.rearDark = 0.1f; }
            { auto& p = make ("Wandering Ghost");
              p.mode = ModeRandom; p.dist = 0.5f; p.wanderAmount = 150.0f; p.wanderRate = 0.3f; p.seed = 7;
              p.spread = 0.2f; p.air = 1.0f;
              p.rearDark = 0.3f; p.closeBright = 0.5f; p.distSpreadOn = 1; p.distSpread = 0.6f; p.floorDb = -48.0f; }
            { auto& p = make ("Sweep Round");
              p.mode = ModeSweep; p.angle = 0.0f; p.pathA = -170.0f; p.pathB = 170.0f; p.speed = 90.0f; p.dist = 0.4f;
              p.phase = 0.25f; p.distSpreadOn = 1; p.closeBright = 0.2f; p.rearDark = 0.1f; }
            { auto& p = make ("Figure-8");
              p.mode = ModeFigure8; p.dist = 0.5f; p.fig8Angle = 70.0f; p.fig8Dist = 0.2f; p.speed = 60.0f;
              p.closeBright = 0.3f; p.distSpreadOn = 1; p.rearDark = 0.1f; p.width = 80.0f; }
            { auto& p = make ("Whisper Circle");
              p.mode = ModeOrbit; p.dist = 0.15f; p.speed = 15.0f; p.orbitDir = -1; p.spread = 0.6f; p.width = 120.0f; p.air = 0.3f;
              p.closeBright = 0.8f; p.closeM = 1.5f; p.rearDark = 0.2f; p.distSpreadOn = 1; p.distSpread = 0.7f; }
            { auto& p = make ("Distant Left");
              p.angle = -60.0f; p.dist = 0.9f; p.distMaxM = 60.0f; p.spread = 0.1f; p.air = 1.0f; p.delayOn = 1; p.doppler = 0;
              p.rolloff = 7.5f; p.refDistM = 1.5f; p.floorDb = -54.0f; p.closeBright = 0.5f; p.closeM = 5.0f; }
            { auto& p = make ("Tempo Orbit");
              p.mode = ModeOrbit; p.dist = 0.45f; p.sync = 1; p.syncBeats = 4.0f; p.orbitDir = 1; p.restartOnPlay = 1;
              p.phase = 0.25f; p.rearDark = 0.1f; p.closeBright = 0.25f; p.distSpreadOn = 1; }
            { auto& p = make ("Pinned to Left Surround");
              p.angle = -90.0f; p.dist = 0.35f; p.focus = 1.0f; p.spread = 0.0f;
              p.keepLR = 1; p.closeBright = 0.3f; p.width = 40.0f; }
            { auto& p = make ("Everywhere");
              p.angle = 0.0f; p.dist = 0.3f; p.spread = 1.0f;
              p.width = 120.0f; p.closeBright = 0.2f; p.floorDb = -48.0f; }
            { auto& p = make ("Slow Weave");
              p.mode = ModeSweep; p.angle = 0.0f; p.pathA = -60.0f; p.pathB = 60.0f; p.sync = 1; p.syncBeats = 8.0f; p.dist = 0.35f; p.spread = 0.1f;
              p.phase = 0.5f; p.distSpreadOn = 1; p.closeBright = 0.25f; p.rearDark = 0.1f; }
            // the fly-bys are appended, so the numbers of the presets above do not change (PanFlyby.h)
            for (const auto& f : kFlybys)
            {
                auto& p = make (f.name);
                applyFlyby (f, p);
                p.floorDb = -54.0f; p.closeBright = 0.4f; p.closeM = 4.0f; p.distSpreadOn = 1; p.distSpread = 0.4f; p.rearDark = 0.1f;   // 2.x: the fly-bys use the close-brightness, floor, rear-dark and distance-spread dials
            }
            return L;
        }();
        return list;
    }

    constexpr float presetEps = 0.0005f;
}

int PanAudioProcessor::presetCount() { return (int) presets().size(); }
int PanAudioProcessor::getNumPrograms() { return presetCount(); }

juce::String PanAudioProcessor::presetName (int index)
{
    return juce::isPositiveAndBelow (index, presetCount()) ? juce::String (presets()[(size_t) index].name) : juce::String();
}

void PanAudioProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, presetCount()))
        return;
    const auto v = presetValues (presets()[(size_t) index].p);
    for (int i = 0; i < numPresetIdx; ++i)
        if (auto* p = param (presetIdx[i]))
            p->setValueNotifyingHost (p->convertTo0to1 (v[(size_t) i]));
    restartMotion();   // a preset starts its movement from the beginning
    currentPreset.store (index);
    apvts.state.setProperty ("preset", index, nullptr);
    editorState.userPreset.clear();
}

bool PanAudioProcessor::presetIsEdited() const
{
    const int idx = juce::jlimit (0, presetCount() - 1, currentPreset.load());
    const auto v = presetValues (presets()[(size_t) idx].p);
    for (int i = 0; i < numPresetIdx; ++i)
        if (std::abs (raw (presetIdx[i]) - v[(size_t) i]) > presetEps * std::max (1.0f, std::abs (v[(size_t) i])))
            return true;
    return false;
}

sk::extra::ParamSet PanAudioProcessor::presetParams()
{
    juce::StringArray ids;
    for (int i = 0; i < numPresetIdx; ++i) ids.add (pp::ids[presetIdx[i]]);
    for (int i : { (int) pp::TrimDb, (int) pp::LfeSend, (int) pp::UseCentre }) ids.add (pp::ids[i]);
    return { apvts, ids };
}

sk::extra::ParamSet PanAudioProcessor::undoParams()
{
    juce::StringArray ids;
    for (int i = 0; i < pp::Count; ++i)
        if (i != pp::Preview) ids.add (pp::ids[i]);
    return { apvts, ids };
}

//==============================================================================
juce::String PanAudioProcessor::paramHelp (const juce::String& id) const
{
    if (id == "angle")        return "Where the sound sits round you: 0 is straight ahead, +90 is your right, -90 your left, and +-180 is behind. Drag the dot on the field, or automate this. With motion on, the movement is added to this angle.";
    if (id == "dist")         return "How far away the sound is, from 0 (right at you) to 1 (as far as the Max distance). Further means quieter and duller, and with Delay on, later. With motion on, the movement is added to this.";
    if (id == "distMaxM")     return "How many metres the Distance knob's 1 stands for. The knob is a log curve: the first part of it stays close and the metres pile up toward 1, so the level falls gently at first. The rings on the field are marked in metres.";
    if (id == "spread")       return "How wide the source is. 0 is a point that sits between two speakers; more makes it a wider arc of the ring; 1 is the whole ring evenly. Spread blurs where the sound is. Focus keeps it on a speaker; Width (stereo) separates left from right.";
    if (id == "focus")        return "Snaps the sound to the nearest speaker instead of sharing it between two. 0 is a smooth blend, 1 is one speaker at a time (a hard jump when the sound passes the midpoint). Unlike Spread, Focus never makes it wider.";
    if (id == "width")        return "Stereo input only. Places the left and right channels as two sources this many degrees apart, centred on the Angle. 0 stacks both on one point. Unlike Spread, each channel stays a point (unless you also widen Spread).";
    if (id == "useCentre")    return "On: the centre speaker takes part in the front. Off: nothing plays in the centre speaker, and the front is a phantom centre between left and right.";
    if (id == "rolloff")      return "How fast the sound gets quieter with distance, in dB per doubling of the distance beyond the Reference distance. 6 is natural (1/r). 0 keeps it the same level at any distance.";
    if (id == "refDistM")     return "Distances up to this many metres play at full level; the Rolloff starts beyond it.";
    if (id == "floorDb")      return "The quietest the distance can make the sound. It never fades below this.";
    if (id == "air")          return "How much the highs are lost with distance, like air soaking up treble. 0 keeps the sound bright at any distance; 1 is natural: very dull at the far end.";
    if (id == "hardOut")      return "Sends the sound to a fixed place instead of panning it: the front pair, the centre, the side surrounds, the rear surrounds or the LFE alone. A stereo sound keeps its left and right. Distance level, Air and Output still apply. Pan: the normal panning.";
    if (id == "keepLR")       return "Stereo input only. Off: the image turns with the source, so behind you the left channel plays on your right. On: left stays on your left and right on your right when the source is behind you.";
    if (id == "closeBright")  return "Keeps the highs of a close sound and takes them off a far one: all the highs up to the Close distance, then darker and darker the further out it goes. 0 is off. Works with Air Absorption: the darker of the two wins.";
    if (id == "closeM")       return "The distance, in metres, up to which a sound keeps all its highs when Close Brightness is on.";
    if (id == "rearDark")     return "Takes the highs off the surround speakers: the sides a little, the rears more. Use it so the front keeps the focus and the room behind you does not compete. 0 is off.";
    if (id == "delayOn")      return "Adds the travel time of sound to the distance: 343 m/s, so 34 m is 100 ms. When the source moves, the delay glides slowly, with almost no pitch change. Switching it on or off crossfades.";
    if (id == "doppler")      return "Needs Delay. On: the delay follows the distance exactly, so a source that moves toward you rises in pitch and away from you falls, like a real passing sound. Off: the delay glides gently, with no audible pitch change.";
    if (id == "distSpreadOn") return "On: distance changes the width, so a near sound is wider and diffuse and a far one is narrower and more pinpoint.";
    if (id == "distSpread")   return "How strongly distance changes the Spread, when Distance Spread is on.";
    if (id == "lfeSend")      return "Sends the low end (below 120 Hz) of the input to the LFE channel. It follows the distance level and Output, but not the angle. 0 keeps the LFE silent.";
    if (id == "trimDb")       return "Overall output level (the panned sound and the dry sound together).";
    if (id == "mode")         return "How the sound moves. Still: it stays at the Angle and Distance. Line: a straight line across the field between A and B (it comes close to you mid-way). Orbit: a circle round you. Fig-8: a figure of eight. Wander: a smooth random walk. Sweep: an arc back and forth between A and B.";
    if (id == "speed")        return "How fast it moves, in degrees per second. For Orbit and Figure-8, 360 divided by this is the time of one lap. For Line and Sweep it is how fast it crosses from A to B. Not used by Wander or when Sync is on.";
    if (id == "orbitDir")     return "Which way the Orbit goes: clockwise (towards your right, seen from above) or anticlockwise.";
    if (id == "sync")         return "On: one full movement takes a fixed number of beats of the host tempo, instead of the Speed. While the host plays, the movement is locked to the song position. Not used by Wander.";
    if (id == "syncBeats")    return "Beats for one full movement when Sync is on (a lap, a figure, or A to B and back).";
    if (id == "loop")         return "On: the movement repeats. Off: it plays once (Orbit and Figure-8: one lap; Line and Sweep: A to B) and then stops where it ends. Use RESTART to run it again.";
    if (id == "phase")        return "Where in the movement it starts, as a share of one cycle. Shifts the movement in time without changing its speed.";
    if (id == "restartOnPlay") return "On: the movement starts again from the beginning each time the host starts playing.";
    if (id == "pathA")        return "Line and Sweep start point, in degrees from the Angle. Drag the A marker on the field.";
    if (id == "pathB")        return "Line and Sweep end point, in degrees from the Angle. Drag the B marker on the field.";
    if (id == "fig8Angle")    return "How far the Figure-8 swings left and right of the Angle, in degrees.";
    if (id == "fig8Dist")     return "How far the Figure-8 swings in distance (in and out), as a share of the full distance range.";
    if (id == "wanderAmount") return "How far the Wander can stray from the Angle, in degrees either side.";
    if (id == "wanderRate")   return "How often the Wander picks a new direction to drift towards, per second. Higher is busier.";
    if (id == "seed")         return "Picks the random path of the Wander. The same number always gives the same path.";
    if (id == "mix")          return "Balance between the dry input and the panned sound. At 100% only the panned sound is heard (the normal setting). Below, the dry input is added to the front left and right.";
    if (id == "preview")      return "Hear the surround result on headphones: all the speakers are rendered binaurally to outputs 1 and 2. For checking only, turn it off to render.";
    return {};
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout PanAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addF = [&layout] (int idx, const juce::String& name, float lo, float hi, float step, float def,
                           const juce::String& unit, float centre = 0.0f)
    {
        juce::NormalisableRange<float> r (lo, hi, step);
        if (centre > lo && centre < hi) r.setSkewForCentre (centre);
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { pp::ids[idx], 1 }, name, r, def,
            juce::AudioParameterFloatAttributes().withLabel (unit)));
    };
    auto addB = [&layout] (int idx, const juce::String& name, bool def)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { pp::ids[idx], 1 }, name, def));
    };
    auto addI = [&layout] (int idx, const juce::String& name, int lo, int hi, int def)
    {
        layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { pp::ids[idx], 1 }, name, lo, hi, def));
    };
    auto addC = [&layout] (int idx, const juce::String& name, const juce::StringArray& choices, int def)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { pp::ids[idx], 1 }, name, choices, def));
    };

    const pan71::Params d;   // defaults from the engine header

    addF (pp::Angle,    "Angle",    -180.0f, 180.0f, 0.1f, d.angle, "deg");
    addF (pp::Dist,     "Distance", 0.0f, 1.0f, 0.001f, pp::defaultDist, "");
    addF (pp::DistMaxM, "Max Distance", 1.0f, 300.0f, 0.1f, d.distMaxM, "m", 30.0f);
    addF (pp::Spread,   "Spread",   0.0f, 1.0f, 0.001f, d.spread, "");
    addF (pp::Focus,    "Focus",    0.0f, 1.0f, 0.001f, d.focus, "");
    addF (pp::Width,    "Width",    0.0f, 180.0f, 0.1f, d.width, "deg");
    addB (pp::UseCentre, "Use Centre", d.useCentre != 0);

    addC (pp::HardOut,  "Hard Output", { "Pan", "Front L R", "Centre", "Sides", "Rears", "LFE" }, d.hardOut);
    addB (pp::KeepLR,   "Keep L/R", d.keepLR != 0);
    addF (pp::CloseBright, "Close Brightness", 0.0f, 1.0f, 0.01f, d.closeBright, "");
    addF (pp::CloseM,   "Close Distance", 0.5f, 30.0f, 0.1f, d.closeM, "m", 3.0f);
    addF (pp::RearDark, "Rear Darkness", 0.0f, 1.0f, 0.01f, d.rearDark, "");

    addF (pp::Rolloff,  "Rolloff",  0.0f, 24.0f, 0.1f, d.rolloff, "dB");
    addF (pp::RefDistM, "Reference Distance", 0.1f, 10.0f, 0.01f, d.refDistM, "m", 1.0f);
    addF (pp::FloorDb,  "Level Floor", -96.0f, 0.0f, 0.1f, d.floorDb, "dB");
    addF (pp::Air,      "Air Absorption", 0.0f, 1.0f, 0.01f, d.air, "");
    addB (pp::DelayOn,  "Delay", d.delayOn != 0);
    addB (pp::Doppler,  "Doppler", d.doppler != 0);
    addB (pp::DistSpreadOn, "Distance Spread", d.distSpreadOn != 0);
    addF (pp::DistSpread, "Distance Spread Amount", 0.0f, 1.0f, 0.01f, d.distSpread, "");

    addF (pp::LfeSend,  "LFE Send", 0.0f, 1.0f, 0.01f, d.lfeSend, "");
    addF (pp::TrimDb,   "Output", -24.0f, 12.0f, 0.1f, d.trimDb, "dB");

    addC (pp::Mode,     "Motion", { "Still", "Line", "Orbit", "Figure-8", "Wander", "Sweep" }, d.mode);
    addF (pp::Speed,    "Speed", 1.0f, 720.0f, 0.1f, d.speed, "deg/s", 90.0f);
    addC (pp::OrbitDir, "Orbit Direction", { "Clockwise", "Anticlockwise" }, d.orbitDir > 0 ? 0 : 1);
    addB (pp::Sync,     "Sync", d.sync != 0);
    addF (pp::SyncBeats, "Sync Beats", 0.25f, 16.0f, 0.25f, d.syncBeats, "beats", 4.0f);
    addB (pp::Loop,     "Loop", d.loop != 0);
    addF (pp::Phase,    "Phase", 0.0f, 1.0f, 0.001f, d.phase, "");
    addB (pp::RestartOnPlay, "Restart On Play", d.restartOnPlay != 0);
    addF (pp::PathA,    "Path A", -180.0f, 180.0f, 0.1f, d.pathA, "deg");
    addF (pp::PathB,    "Path B", -180.0f, 180.0f, 0.1f, d.pathB, "deg");
    addF (pp::Fig8Angle, "Figure-8 Angle", 0.0f, 180.0f, 0.1f, d.fig8Angle, "deg");
    addF (pp::Fig8Dist, "Figure-8 Distance", 0.0f, 1.0f, 0.001f, d.fig8Dist, "");
    addF (pp::WanderAmount, "Wander Amount", 0.0f, 180.0f, 0.1f, d.wanderAmount, "deg");
    addF (pp::WanderRate, "Wander Rate", 0.01f, 10.0f, 0.01f, d.wanderRate, "Hz", 1.0f);
    addI (pp::Seed,     "Wander Seed", 0, 999, d.seed);

    addF (pp::Mix, "Mix", 0.0f, 100.0f, 1.0f, 100.0f, "%");   // a panner: wet by default
    addB (pp::Preview, "Headphone Preview", false);

    return layout;
}

//==============================================================================
PanAudioProcessor::PanAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::discreteChannels (8), true)),
      apvts (*this, nullptr, "Pan71", createParameterLayout()),
      engine (std::make_unique<pan71::Engine>())
{
    for (int i = 0; i < pp::Count; ++i)
        pv[(size_t) i] = apvts.getRawParameterValue (pp::ids[i]);

    // a valid View for an editor opened before the first prepareToPlay
    engine->setParams (readParams());
    engine->prepare (44100.0, 512);

    // Summoner Link. Left out: what is set once for the track, and the seed (another room at every step)
    strings = std::make_unique<sk::sa::PuppetStrings> (*this, apvts, "Pan71", pp::ids, pp::Count, std::initializer_list<const char*> { "seed", "useCentre", "preview", "restartOnPlay" });
}

bool PanAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // 7.1 (8 outputs), 5.1 (6 outputs: sides and rears share the surrounds), or stereo
    // (2 outputs: always the headphone preview)
    return sk::sa::layoutOk (layouts, 1, numOut);
}

pan71::Params PanAudioProcessor::readParams (bool audio) const
{
    pan71::Params p;
    auto f = [this, audio] (int i) { return audio ? now (i) : raw (i); };
    auto n = [&f] (int i) { return (int) std::lround (f (i)); };

    p.angle = f (pp::Angle); p.dist = f (pp::Dist); p.distMaxM = f (pp::DistMaxM);
    p.spread = f (pp::Spread); p.focus = f (pp::Focus); p.width = f (pp::Width);
    p.useCentre = n (pp::UseCentre);
    p.rolloff = f (pp::Rolloff); p.refDistM = f (pp::RefDistM); p.floorDb = f (pp::FloorDb); p.air = f (pp::Air);
    p.closeBright = f (pp::CloseBright); p.closeM = f (pp::CloseM); p.rearDark = f (pp::RearDark);
    p.hardOut = n (pp::HardOut); p.keepLR = n (pp::KeepLR);
    p.delayOn = n (pp::DelayOn); p.doppler = n (pp::Doppler);
    p.distSpreadOn = n (pp::DistSpreadOn); p.distSpread = f (pp::DistSpread);
    p.lfeSend = f (pp::LfeSend);
    p.trimDb = 0.0f;                 // the output trim is applied in processBlock, to the panned and the dry sound together
    p.mode = n (pp::Mode); p.speed = f (pp::Speed);
    p.orbitDir = n (pp::OrbitDir) == 0 ? 1 : -1;
    p.sync = n (pp::Sync); p.syncBeats = f (pp::SyncBeats);
    p.loop = n (pp::Loop); p.phase = f (pp::Phase); p.restartOnPlay = n (pp::RestartOnPlay);
    p.restartCount = restartCount.load();
    p.pathA = f (pp::PathA); p.pathB = f (pp::PathB);
    p.fig8Angle = f (pp::Fig8Angle); p.fig8Dist = f (pp::Fig8Dist);
    p.wanderAmount = f (pp::WanderAmount); p.wanderRate = f (pp::WanderRate);
    p.seed = n (pp::Seed);
    return p;
}

void PanAudioProcessor::prepareToPlay (double sampleRate, int)
{
    fs = sampleRate > 0.0 ? sampleRate : 44100.0;

    engine->setParams (readParams());
    engine->prepare (fs, chunk);

    outStage.prepare (fs, raw (pp::Mix), raw (pp::TrimDb));
}

void PanAudioProcessor::processInner (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numIn      = getTotalNumInputChannels();
    const int outCh      = getTotalNumOutputChannels();
    outChannels.store (outCh);
    inChannels.store (numIn);
    if (buffer.getNumChannels() < juce::jmax (2, outCh))
    {
        buffer.clear();
        return;
    }

    strings->begin (getPlayHead(), fs, buffer, numIn);
    const bool stereoIn = numIn >= 2;
    const bool preview  = outCh == 2 || now (pp::Preview) > 0.5f;

    // transport: tempo and song position for the synced movement, restart when playback starts
    {
        const auto t = sk::sa::readTransport (getPlayHead(), bpm.load());
        bpm.store (t.bpm);
        // without a song position the synced movement just free-runs at the tempo
        engine->setTransport (t.bpm, t.ppq, t.hasPpq && t.playing);
    }
    engine->setParams (readParams (true));

    outStage.setTargets (now (pp::Mix), now (pp::TrimDb));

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

        // dry: stereo to the front L / R; mono to both at -3 dB
        const float dryG = stereoIn ? 1.0f : 0.7071f;

        outStage.render (eo, inL, inR, dryG, ch, outCh, preview, s0, len);
    }
    strings->end (buffer, fs);
}

juce::AudioProcessorEditor* PanAudioProcessor::createEditor()
{
    return new sk::extra::ScaledWindow (*this, std::make_unique<PanAudioProcessorEditor> (*this),
                                        PanAudioProcessorEditor::designW, PanAudioProcessorEditor::designH, editorState.uiScale);
}

void PanAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    sk::sa::saveState (apvts, editorState, currentPreset.load(), destData);
}

void PanAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const int p = sk::sa::loadState (apvts, editorState, data, sizeInBytes, presetCount());
    if (p >= 0)
        currentPreset.store (p);
}

SK_STANDALONE_ENTRY (PanAudioProcessor)
