#include "LoudmarkProcessor.h"
#include "SummonerKit/SkStandalone.h"
#include "LoudmarkEditor.h"
#include <cmath>

using namespace loudmark;

juce::String LoudmarkAudioProcessor::paramHelp (const juce::String& id) const
{
    if (id == "spec")      return "The loudness standard to check against. Picking one sets the target, ceiling and tolerance (you can see them change). Editing any of those three switches this to Custom.";
    if (id == "target")    return "The integrated loudness you are aiming for, in LUFS. Match mode lands the whole clip here; Ride mode steers toward it.";
    if (id == "ceiling")   return "The true-peak ceiling in dBTP. The limiter (Match and Ride) keeps the output under it; Meter mode only reports.";
    if (id == "tolerance") return "How far the integrated loudness may be from the target and still PASS, in LU (plus or minus).";
    if (id == "mode")      return "Meter: audio passes through untouched, you just read the meters. Match: measure the whole clip once, then a fixed gain plus a true-peak limiter lands it on the target. Ride: a slow automatic gain rider (up to 12 dB) plus the limiter, for live or unknown material.";
    if (id == "bypass")    return "Plays the audio untouched (as Meter mode) with the same delay, so nothing shifts when you toggle it.";
    if (id == "measure")   return "Match mode: press, play the whole clip or mix, then press again. The gain needed to hit the target is stored and applied.";
    if (id == "reset")     return "Clears the integrated loudness, LRA, peak hold, the average and max readings and the history so you can start again. In Match mode it also clears the stored gain.";
    if (id == "momentary") return "Momentary loudness (400 ms window), in LUFS. The line marks the target.";
    if (id == "shortterm") return "Short-term loudness (3 s window), in LUFS. The line marks the target.";
    if (id == "integrated") return "Integrated loudness of everything since the last reset (gated, BS.1770-4), in LUFS. This is the number the spec judges.";
    if (id == "truepeak")  return "True peak in dBTP: the current value and the highest since reset (the small tick). The line marks the ceiling.";
    if (id == "lra")       return "Loudness range in LU (EBU Tech 3342): how much the loudness moves. Reads 0 until 3 seconds are measured.";
    if (id == "gr")        return "Limiter gain reduction in dB. Zero in Meter mode and while measuring.";
    if (id == "badge")     return "PASS when the integrated loudness is within tolerance of the target and the true peak never passed the ceiling. Otherwise it says OVER or UNDER and why.";
    if (id == "history")   return "Momentary (thin) and short-term (bold) loudness over the last two minutes while this window is open. The dashed line is the target.";
    return {};
}

juce::AudioProcessorValueTreeState::ParameterLayout LoudmarkAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    juce::StringArray specNames;
    for (int i = 0; i < kNumSpecs; ++i) specNames.add (kSpecs[i].name);

    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "spec", 1 }, "Spec", specNames, (int) kSpecEbuR128));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "target", 1 }, "Target",
        juce::NormalisableRange<float> (-40.0f, -5.0f, 0.1f), kSpecs[kSpecEbuR128].targetLufs,
        juce::AudioParameterFloatAttributes().withLabel ("LUFS")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "ceiling", 1 }, "Ceiling",
        juce::NormalisableRange<float> (-12.0f, 0.0f, 0.1f), kSpecs[kSpecEbuR128].ceilingDbtp,
        juce::AudioParameterFloatAttributes().withLabel ("dBTP")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "tolerance", 1 }, "Tolerance",
        juce::NormalisableRange<float> (0.1f, 6.0f, 0.1f), kSpecs[kSpecEbuR128].toleranceLU,
        juce::AudioParameterFloatAttributes().withLabel ("LU")));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Mode",
        juce::StringArray { "Meter", "Match", "Ride" }, (int) kModeMeter));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));
    return layout;
}

LoudmarkAudioProcessor::LoudmarkAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Loudmark", createParameterLayout())
{
    pSpec = apvts.getRawParameterValue ("spec");
    pTarget = apvts.getRawParameterValue ("target");
    pCeiling = apvts.getRawParameterValue ("ceiling");
    pTol = apvts.getRawParameterValue ("tolerance");
    pMode = apvts.getRawParameterValue ("mode");
    pBypass = apvts.getRawParameterValue ("bypass");
    for (int i = 0; i < kMaxChannels; ++i) chanMap[i] = i;
    for (auto* id : { "spec", "target", "ceiling", "tolerance", "mode" })
        apvts.addParameterListener (id, this);
}

LoudmarkAudioProcessor::~LoudmarkAudioProcessor()
{
    sk::closeEditorFirst (*this);
    cancelPendingUpdate();
    for (auto* id : { "spec", "target", "ceiling", "tolerance", "mode" })
        apvts.removeParameterListener (id, this);
}

// an LFE-only track (one channel, the LFE): measured as one channel
static bool isLfeOnly (const juce::AudioChannelSet& s)
{
    return s.size() == 1 && s.getTypeOfChannel (0) == juce::AudioChannelSet::LFE;
}

bool LoudmarkAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo()
        || in == juce::AudioChannelSet::create5point1() || in == juce::AudioChannelSet::create7point1()
        || in == juce::AudioChannelSet::create7point1SDDS()
        || in == juce::AudioChannelSet::quadraphonic() || in == juce::AudioChannelSet::create5point0() || isLfeOnly (in);
}

// The engine wants L R C LFE Ls Rs (Lsr Rsr). JUCE's buffer order is the DAW's, so look each slot up by
// channel type; if the layout is not recognised, fall back to plain buffer order.
void LoudmarkAudioProcessor::buildChannelMap (const juce::AudioChannelSet& set)
{
    using CT = juce::AudioChannelSet;
    for (int i = 0; i < kMaxChannels; ++i) chanMap[i] = i;
    const int n = set.size();
    padded = false;
    for (int i = 0; i < kMaxChannels; ++i) chanMap[i] = i;
    if (n == 4 || n == 5)
    {
        // quad (L R Ls Rs) and 5.0 (L R C Ls Rs) are 5.1 with the empty slots empty: the engine's weights and roles stay right
        const CT::ChannelType want[6] = { CT::left, CT::right, CT::centre, CT::LFE, CT::leftSurround, CT::rightSurround };
        for (int sl = 0; sl < 6; ++sl) { const int idx = set.getChannelIndexForType (want[sl]); chanMap[sl] = idx >= 0 && idx < n ? idx : -1; }
        padded = true;
        return;
    }
    if (n != 6 && n != 8) return;
    if (set == CT::create7point1SDDS()) return; // L R C LFE Ls Rs Lc Rc: already in engine order for slots 0..5

    const bool eight = (n == 8);
    const CT::ChannelType sideL = CT::leftSurroundSide, sideR = CT::rightSurroundSide;
    const CT::ChannelType types[8][2] = {
        { CT::left, CT::left }, { CT::right, CT::right }, { CT::centre, CT::centre }, { CT::LFE, CT::LFE },
        { eight ? sideL : CT::leftSurround,  eight ? CT::leftSurround  : sideL },
        { eight ? sideR : CT::rightSurround, eight ? CT::rightSurround : sideR },
        { CT::leftSurroundRear, CT::leftSurroundRear }, { CT::rightSurroundRear, CT::rightSurroundRear } };

    int map[8];
    bool used[8] = {};
    for (int s = 0; s < n; ++s)
    {
        int idx = set.getChannelIndexForType (types[s][0]);
        if (idx < 0) idx = set.getChannelIndexForType (types[s][1]);
        if (idx < 0 || idx >= n || used[idx]) return; // not understood: keep identity
        used[idx] = true;
        map[s] = idx;
    }
    for (int s = 0; s < n; ++s) chanMap[s] = map[s];
}

void LoudmarkAudioProcessor::prepareToPlay (double sampleRate, int)
{
    const auto set = getBus (true, 0) != nullptr ? getBus (true, 0)->getCurrentLayout() : juce::AudioChannelSet::stereo();
    hostCh = set.size();
    engineCh = juce::jlimit (1, kMaxChannels, (hostCh == 4 || hostCh == 5) ? 6 : hostCh);
    buildChannelMap (set);
    scratch.assign (8192, 0.0f);
    // 7.1 SDDS has centre-left/right in slots 6..7: weight 1.0 there, not the 1.41 surround weight.
    engine.setRearSurroundsWeighted (! (set == juce::AudioChannelSet::create7point1SDDS()));
    engine.prepare (sampleRate, engineCh);
    sampleRateHz.store (sampleRate > 0.0 ? sampleRate : 48000.0);
    measuring.store (false);
    measuredSamples.store (0);
    setLatencySamples (engine.getLatencySamples()); // constant in every mode
    lastSpec = (int) pSpec->load();
}

void LoudmarkAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n <= 0 || buffer.getNumChannels() < hostCh) return;

    engine.setSpec (pTarget->load(), pCeiling->load(), pTol->load());
    engine.setMode (pBypass->load() > 0.5f ? (int) kModeMeter : (int) pMode->load());

    float* ptrs[kMaxChannels];
    if (! padded)
    {
        for (int s = 0; s < engineCh; ++s) ptrs[s] = buffer.getWritePointer (chanMap[s]);
        engine.process (ptrs, n);
    }
    else
    {
        // quad / 5.0: the empty slots of the 5.1 the engine works on get silence, in chunks that fit the scratch
        const int chunk = (int) scratch.size() / 2;
        for (int off = 0; off < n; off += chunk)
        {
            const int len = std::min (chunk, n - off);
            int empty = 0;
            for (int s = 0; s < engineCh; ++s)
            {
                if (chanMap[s] >= 0) ptrs[s] = buffer.getWritePointer (chanMap[s]) + off;
                else { float* z = scratch.data() + (size_t) (empty++) * (size_t) chunk; std::fill (z, z + len, 0.0f); ptrs[s] = z; }
            }
            engine.process (ptrs, len);
        }
    }

    if (measuring.load()) measuredSamples.fetch_add (n);
}

void LoudmarkAudioProcessor::toggleMeasure()
{
    if (measuring.exchange (false))
    {
        engine.stopMeasure();
        return;
    }
    measuredSamples.store (0);
    measuring.store (true);
    engine.startMeasure();
}

void LoudmarkAudioProcessor::resetMeters()
{
    measuring.store (false);
    measuredSamples.store (0);
    engine.clearMeasure();
    resetEpoch.fetch_add (1);
}

void LoudmarkAudioProcessor::parameterChanged (const juce::String& id, float)
{
    if (loading.load() || applying.load()) return;
    if (id == "mode" || id == "spec" || id == "target" || id == "ceiling" || id == "tolerance")
        triggerAsyncUpdate();
}

// Message thread: a spec choice writes its target / ceiling / tolerance; editing one of those flips to Custom.
void LoudmarkAudioProcessor::handleAsyncUpdate()
{
    if (loading.load()) return;

    // Leaving Match while a measurement runs: finish it instead of leaving the limiter off.
    if ((int) pMode->load() != (int) kModeMatch && measuring.load())
    {
        measuring.store (false);
        engine.stopMeasure();
    }

    auto setParam = [this] (const char* id, float v)
    {
        if (auto* p = apvts.getParameter (id))
        {
            const float n01 = p->convertTo0to1 (v);
            if (std::abs (p->getValue() - n01) > 1.0e-6f)
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (n01);
                p->endChangeGesture();
            }
        }
    };

    const int s = juce::jlimit (0, (int) kNumSpecs - 1, (int) pSpec->load());
    applying.store (true);
    if (s != lastSpec)
    {
        lastSpec = s;
        if (s != kSpecCustom)
        {
            setParam ("target", kSpecs[s].targetLufs);
            setParam ("ceiling", kSpecs[s].ceilingDbtp);
            setParam ("tolerance", kSpecs[s].toleranceLU);
        }
    }
    else if (s != kSpecCustom)
    {
        if (std::abs (pTarget->load() - kSpecs[s].targetLufs) > 0.05f
            || std::abs (pCeiling->load() - kSpecs[s].ceilingDbtp) > 0.05f
            || std::abs (pTol->load() - kSpecs[s].toleranceLU) > 0.05f)
        {
            lastSpec = (int) kSpecCustom;
            setParam ("spec", (float) kSpecCustom);
        }
    }
    applying.store (false);
}

juce::AudioProcessorEditor* LoudmarkAudioProcessor::createEditor()
{
    return new sk::extra::ScaledWindow (*this, std::make_unique<LoudmarkAudioProcessorEditor> (*this),
                                        LoudmarkAudioProcessorEditor::designW, LoudmarkAudioProcessorEditor::designH, editorState.uiScale);
}

void LoudmarkAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    sk::sa::saveState (apvts, editorState, -1, destData);   // no factory-preset index: the spec is a parameter
}

void LoudmarkAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        editorState.load (tree);
        loading.store (true); // keep saved values as they are: don't re-apply the spec
        cancelPendingUpdate();
        apvts.replaceState (tree);
        lastSpec = (int) pSpec->load();
        loading.store (false);
    }
}

SK_STANDALONE_ENTRY (LoudmarkAudioProcessor)
