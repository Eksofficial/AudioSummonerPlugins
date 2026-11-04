#include "PanProcessor.h"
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
        pp::PathA, pp::PathB, pp::Fig8Angle, pp::Fig8Dist, pp::WanderAmount, pp::WanderRate, pp::Seed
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

            { auto& p = make ("Front Centre"); p.angle = 0.0f; p.dist = 0.3f; }
            { auto& p = make ("Behind You"); p.angle = 180.0f; p.dist = 0.25f; p.spread = 0.05f; }
            { auto& p = make ("Slow Orbit");
              p.mode = ModeOrbit; p.dist = 0.45f; p.speed = 20.0f; p.orbitDir = 1; p.spread = 0.1f; }
            { auto& p = make ("Fast Orbit");
              p.mode = ModeOrbit; p.dist = 0.4f; p.speed = 240.0f; p.orbitDir = 1; p.spread = 0.15f; }
            { auto& p = make ("Fly-by Left to Right");
              p.mode = ModeLine; p.angle = 0.0f; p.pathA = -80.0f; p.pathB = 80.0f; p.speed = 50.0f; p.loop = 0;
              p.restartOnPlay = 1; p.dist = 0.7f; p.distMaxM = 40.0f; p.rolloff = 6.0f; p.air = 1.0f;
              p.delayOn = 1; p.doppler = 1; }
            { auto& p = make ("Wandering Ghost");
              p.mode = ModeRandom; p.dist = 0.5f; p.wanderAmount = 150.0f; p.wanderRate = 0.3f; p.seed = 7;
              p.spread = 0.2f; p.air = 1.0f; }
            { auto& p = make ("Sweep Round");
              p.mode = ModeSweep; p.angle = 0.0f; p.pathA = -170.0f; p.pathB = 170.0f; p.speed = 90.0f; p.dist = 0.4f; }
            { auto& p = make ("Figure-8");
              p.mode = ModeFigure8; p.dist = 0.5f; p.fig8Angle = 70.0f; p.fig8Dist = 0.2f; p.speed = 60.0f; }
            { auto& p = make ("Whisper Circle");
              p.mode = ModeOrbit; p.dist = 0.15f; p.speed = 15.0f; p.orbitDir = -1; p.spread = 0.6f; p.width = 120.0f; p.air = 0.3f; }
            { auto& p = make ("Distant Left");
              p.angle = -60.0f; p.dist = 0.9f; p.distMaxM = 60.0f; p.spread = 0.1f; p.air = 1.0f; p.delayOn = 1; p.doppler = 0; }
            { auto& p = make ("Tempo Orbit");
              p.mode = ModeOrbit; p.dist = 0.45f; p.sync = 1; p.syncBeats = 4.0f; p.orbitDir = 1; p.restartOnPlay = 1; }
            { auto& p = make ("Pinned to Left Surround");
              p.angle = -90.0f; p.dist = 0.35f; p.focus = 1.0f; p.spread = 0.0f; }
            { auto& p = make ("Everywhere");
              p.angle = 0.0f; p.dist = 0.3f; p.spread = 1.0f; }
            { auto& p = make ("Slow Weave");
              p.mode = ModeSweep; p.angle = 0.0f; p.pathA = -60.0f; p.pathB = 60.0f; p.sync = 1; p.syncBeats = 8.0f; p.dist = 0.35f; p.spread = 0.1f; }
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
    if (id == "distMaxM")     return "How many metres the Distance knob's 1 stands for. The rings on the field are marked in metres up to this.";
    if (id == "spread")       return "How wide the source is. 0 is a point that sits between two speakers; more makes it a wider arc of the ring; 1 is the whole ring evenly. Spread blurs where the sound is. Focus keeps it on a speaker; Width (stereo) separates left from right.";
    if (id == "focus")        return "Snaps the sound to the nearest speaker instead of sharing it between two. 0 is a smooth blend, 1 is one speaker at a time (a hard jump when the sound passes the midpoint). Unlike Spread, Focus never makes it wider.";
    if (id == "width")        return "Stereo input only. Places the left and right channels as two sources this many degrees apart, centred on the Angle. 0 stacks both on one point. Unlike Spread, each channel stays a point (unless you also widen Spread).";
    if (id == "useCentre")    return "On: the centre speaker takes part in the front. Off: nothing plays in the centre speaker, and the front is a phantom centre between left and right.";
    if (id == "rolloff")      return "How fast the sound gets quieter with distance, in dB per doubling of the distance beyond the Reference distance. 6 is natural (1/r). 0 keeps it the same level at any distance.";
    if (id == "refDistM")     return "Distances up to this many metres play at full level; the Rolloff starts beyond it.";
    if (id == "floorDb")      return "The quietest the distance can make the sound. It never fades below this.";
    if (id == "air")          return "How much the highs are lost with distance, like air soaking up treble. 0 keeps the sound bright at any distance; 1 is natural: very dull at the far end.";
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
}

bool PanAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // 7.1 (8 outputs), 5.1 (6 outputs: sides and rears share the surrounds), or stereo
    // (2 outputs: always the headphone preview). The input is mono or stereo.
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    const int o = out.size();
    return (o == numOut || o == 6 || o == 2) && (in.size() == 1 || in.size() == 2);
}

pan71::Params PanAudioProcessor::readParams() const
{
    pan71::Params p;
    auto f = [this] (int i) { return pv[(size_t) i]->load(); };
    auto n = [&f] (int i) { return (int) std::lround (f (i)); };

    p.angle = f (pp::Angle); p.dist = f (pp::Dist); p.distMaxM = f (pp::DistMaxM);
    p.spread = f (pp::Spread); p.focus = f (pp::Focus); p.width = f (pp::Width);
    p.useCentre = n (pp::UseCentre);
    p.rolloff = f (pp::Rolloff); p.refDistM = f (pp::RefDistM); p.floorDb = f (pp::FloorDb); p.air = f (pp::Air);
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
    const float m = raw (pp::Mix) * 0.01f;
    init (smWet, std::min (1.0f, 2.0f * m));
    init (smDry, std::min (1.0f, 2.0f * (1.0f - m)));
    init (smOut, juce::Decibels::decibelsToGain (raw (pp::TrimDb)));
}

void PanAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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

    const bool stereoIn = numIn >= 2;
    const bool preview  = outCh == 2 || raw (pp::Preview) > 0.5f;

    // transport: tempo and song position for the synced movement, restart when playback starts
    {
        double b = bpm.load();
        double ppq = 0.0;
        bool playing = false;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                if (auto t = pos->getBpm()) b = *t;
                // without a song position the synced movement just free-runs at the tempo
                if (auto q = pos->getPpqPosition()) { ppq = *q; playing = pos->getIsPlaying(); }
            }
        bpm.store (b);
        engine->setTransport (b, ppq, playing);
    }
    engine->setParams (readParams());

    const float mixV = raw (pp::Mix) * 0.01f;
    smWet.setTargetValue (std::min (1.0f, 2.0f * mixV));
    smDry.setTargetValue (std::min (1.0f, 2.0f * (1.0f - mixV)));
    smOut.setTargetValue (juce::Decibels::decibelsToGain (raw (pp::TrimDb)));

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

        for (int n = 0; n < len; ++n)
        {
            const float wet = smWet.getNextValue(), dry = smDry.getNextValue(), og = smOut.getNextValue();

            // engine order L R C LFE Ls Rs Lsr Rsr -> processor order L R C LFE Lb Rb Ls Rs (rears -> Lb Rb, sides -> Ls Rs)
            float y[numOut] = { eOut[0][n], eOut[1][n], eOut[2][n], eOut[3][n],
                                eOut[6][n], eOut[7][n], eOut[4][n], eOut[5][n] };
            for (int i = 0; i < numOut; ++i) y[i] *= wet;
            y[0] += dry * dryG * inL[n];
            y[1] += dry * dryG * inR[n];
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

juce::AudioProcessorEditor* PanAudioProcessor::createEditor()
{
    return new sk::extra::ScaledWindow (*this, std::make_unique<PanAudioProcessorEditor> (*this),
                                        PanAudioProcessorEditor::designW, PanAudioProcessorEditor::designH, editorState.uiScale);
}

void PanAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    apvts.state.setProperty ("preset", currentPreset.load(), nullptr);
    auto state = apvts.copyState();
    editorState.save (state);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void PanAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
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
    return new PanAudioProcessor();
}
