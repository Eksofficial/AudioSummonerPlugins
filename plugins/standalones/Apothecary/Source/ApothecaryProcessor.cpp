#include "ApothecaryProcessor.h"
#include "ApothecaryEditor.h"
#include "ApothecaryWindow.h"
#include "SummonerKit/SkStandalone.h"
#include <cmath>

using namespace apo;

juce::String ApothecaryAudioProcessor::paramHelp (const juce::String& id) const
{
    for (int p = 0; p < kNumParams; ++p)
        if (id == kParams[p].id) return kParams[p].help;
    return {};
}

juce::AudioProcessorValueTreeState::ParameterLayout ApothecaryAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    auto add = [&layout] (const ParamInfo& p)
    {
        const juce::ParameterID pid { p.id, 1 };
        if (p.kind == kToggle)
            layout.add (std::make_unique<juce::AudioParameterBool> (pid, p.name, p.def > 0.5f));
        else if (p.kind == kChoice)
            layout.add (std::make_unique<juce::AudioParameterChoice> (pid, p.name, juce::StringArray::fromTokens (p.choices, "|", ""), (int) p.def));
        else
        {
            juce::NormalisableRange<float> range (p.lo, p.hi, 0.0f);
            if (p.centre > p.lo && p.centre < p.hi) range.setSkewForCentre (p.centre);
            layout.add (std::make_unique<juce::AudioParameterFloat> (pid, p.name, range, p.def,
                juce::AudioParameterFloatAttributes().withLabel (p.unit)));
        }
    };
    for (int i = 0; i < kNumParams; ++i) add (kParams[i]);
    return layout;
}

static juce::StringArray allIds()
{
    juce::StringArray ids;
    for (int p = 0; p < kNumParams; ++p) if (p != pBypass) ids.add (kParams[p].id);
    return ids;
}

ApothecaryAudioProcessor::ApothecaryAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Apothecary", createParameterLayout()),
      undoSet { apvts, allIds() }
{
    for (int i = 0; i < kNumParams; ++i) raw[(size_t) i] = apvts.getRawParameterValue (kParams[i].id);
    for (int i = 0; i < kMaxCh; ++i) chanMap[i] = i;
    for (auto* id : { "spec", "target", "ceiling", "maxLra", "specLfeCeil", "context" }) apvts.addParameterListener (id, this);
    startTimerHz (10);
}

ApothecaryAudioProcessor::~ApothecaryAudioProcessor()
{
    sk::closeEditorFirst (*this);
    stopTimer();
    cancelPendingUpdate();
    for (auto* id : { "spec", "target", "ceiling", "maxLra", "specLfeCeil", "context" }) apvts.removeParameterListener (id, this);
}

// an LFE-only track (one channel, the LFE): measured as one channel
static bool isLfeOnly (const juce::AudioChannelSet& s)
{
    return s.size() == 1 && s.getTypeOfChannel (0) == juce::AudioChannelSet::LFE;
}

bool ApothecaryAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in = layouts.getMainInputChannelSet();
    if (in != layouts.getMainOutputChannelSet()) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo()
        || in == juce::AudioChannelSet::create5point1() || in == juce::AudioChannelSet::create7point1()
        || in == juce::AudioChannelSet::quadraphonic() || in == juce::AudioChannelSet::create5point0() || isLfeOnly (in);
}

// Engine order L R C LFE Ls Rs (Lsr Rsr); look each slot up by channel type (as Loudmark).
void ApothecaryAudioProcessor::buildChannelMap (const juce::AudioChannelSet& set)
{
    using CT = juce::AudioChannelSet;
    for (int i = 0; i < kMaxCh; ++i) chanMap[i] = i;
    const int n = set.size();
    padded = false;
    for (int i = 0; i < kMaxCh; ++i) chanMap[i] = i;
    if (n == 4 || n == 5)
    {
        // quad (L R Ls Rs) and 5.0 (L R C Ls Rs) are 5.1 with the empty slots empty: the engine's weights and roles stay right
        const CT::ChannelType want[6] = { CT::left, CT::right, CT::centre, CT::LFE, CT::leftSurround, CT::rightSurround };
        for (int sl = 0; sl < 6; ++sl) { const int idx = set.getChannelIndexForType (want[sl]); chanMap[sl] = idx >= 0 && idx < n ? idx : -1; }
        padded = true;
        return;
    }
    if (n != 6 && n != 8) return;
    const bool eight = (n == 8);
    const CT::ChannelType sideL = CT::leftSurroundSide, sideR = CT::rightSurroundSide;
    const CT::ChannelType types[8][2] = {
        { CT::left, CT::left }, { CT::right, CT::right }, { CT::centre, CT::centre }, { CT::LFE, CT::LFE },
        { eight ? sideL : CT::leftSurround,  eight ? CT::leftSurround  : sideL },
        { eight ? sideR : CT::rightSurround, eight ? CT::rightSurround : sideR },
        { CT::leftSurroundRear, CT::leftSurroundRear }, { CT::rightSurroundRear, CT::rightSurroundRear } };
    int map[8]; bool used[8] = {};
    for (int s = 0; s < n; ++s)
    {
        int idx = set.getChannelIndexForType (types[s][0]);
        if (idx < 0) idx = set.getChannelIndexForType (types[s][1]);
        if (idx < 0 || idx >= n || used[idx]) return;
        used[idx] = true; map[s] = idx;
    }
    for (int s = 0; s < n; ++s) chanMap[s] = map[s];
}

void ApothecaryAudioProcessor::prepareToPlay (double sampleRate, int)
{
    const auto set = getBus (true, 0) != nullptr ? getBus (true, 0)->getCurrentLayout() : juce::AudioChannelSet::stereo();
    hostCh = set.size();
    engineCh = juce::jlimit (1, kMaxCh, (hostCh == 4 || hostCh == 5) ? 6 : hostCh);
    buildChannelMap (set);
    scratch.assign (8192, 0.0f);
    float v[kNumParams]; currentValues (v);
    engine.setParams (v);
    engine.prepare (sampleRate, engineCh);
    applyLatency();   // constant for a sample rate
    tracker.reset();
    restoreReference();
}

bool ApothecaryAudioProcessor::captureReference()
{
    const TapAnalysis& t = analysis.pre;
    if (! t.valid || t.activeSeconds < 3.0f) return false;
    float c[kNumBands]; juce::StringArray parts;
    for (int b = 0; b < kNumBands; ++b) { c[b] = juce::jlimit (-40.0f, 20.0f, t.bandDb[b]); parts.add (juce::String (c[b], 2)); }
    apvts.state.setProperty ("refCurve", parts.joinIntoString (" "), nullptr);
    engine.setReference (c);
    return true;
}

void ApothecaryAudioProcessor::restoreReference()
{
    const auto parts = juce::StringArray::fromTokens (apvts.state.getProperty ("refCurve", "").toString(), " ", "");
    if (parts.size() != kNumBands) return;
    float c[kNumBands];
    for (int b = 0; b < kNumBands; ++b) c[b] = juce::jlimit (-40.0f, 20.0f, parts[b].getFloatValue());
    engine.setReference (c);
}

void ApothecaryAudioProcessor::applyLatency()
{
    setLatencySamples (engine.getLatencySamples());
}

void ApothecaryAudioProcessor::currentValues (float* out) const
{
    for (int p = 0; p < kNumParams; ++p) out[p] = raw[(size_t) p]->load();
}

void ApothecaryAudioProcessor::processInner (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n <= 0 || buffer.getNumChannels() < hostCh) return;
    float v[kNumParams];
    currentValues (v);
    if (hostBypassed.exchange (false)) v[pBypass] = 1.0f;
    engine.setParams (v);
    float* ptrs[kMaxCh];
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
}

// Message thread, 10 Hz: newest analysis, verdict, and (when on) one AUTO step every 6 s.
void ApothecaryAudioProcessor::timerCallback()
{
    if (forgetFix.exchange (false)) { lastFix.clear(); doctorSet.fill (false); }
    if (! engine.readAnalysis (analysis)) return;
    float v[kNumParams]; currentValues (v);
    tracker.update (analysis, v, 0.1);
    // a result is ready: an automatic step that made things worse (or made another problem appear) is taken back
    {
        const Outcome& o = tracker.current().outcome;
        if (o.serial != lastOutcomeSerial)
        {
            lastOutcomeSerial = o.serial;
            if (o.fromAuto && (o.state == 4 || o.state == 5) && o.nRevert > 0)
            {
                setParams (o.revert, o.nRevert);
                say (juce::String ("Auto-Fix took its ") + kRules[o.kind].name + " step back: it did not help");
            }
        }
    }
    if (v[pAuto] > 0.5f && v[pBypass] < 0.5f)
    {
        autoClock += 0.1;
        if (autoClock >= 6.0 && ! tracker.verifying())   // one step at a time: the last one is checked first
        {
            autoClock = 0.0;
            ParamChange ch[12]; int kind = -1;
            const int k = autoStep (tracker.current(), v, ch, 12, &kind);
            if (k > 0)
            {
                ParamChange old[12]; float before = 0.0f;
                for (int i = 0; i < k; ++i) { old[i].param = ch[i].param; old[i].value = v[ch[i].param]; }
                for (int i = 0; i < tracker.current().n; ++i) if (tracker.current().issue[i].kind == kind) before = tracker.current().issue[i].amount;
                setParams (ch, k);
                noteFix (ch, k);
                tracker.fixApplied (kind, before, old, k, true);
            }
        }
    }
    else autoClock = 0.0;
}

void ApothecaryAudioProcessor::setParams (const ParamChange* ch, int n)
{
    std::vector<std::pair<juce::RangedAudioParameter*, float>> changes;
    for (int i = 0; i < n; ++i)
        changes.push_back ({ apvts.getParameter (kParams[ch[i].param].id), ch[i].value });
    sk::sa::applyAsOneUndo (undoSet, editorState, changes);
}

void ApothecaryAudioProcessor::noteFix (const ParamChange* ch, int n)
{
    lastFix.assign (ch, ch + n);
    for (int i = 0; i < n; ++i) { doctorSet[(size_t) ch[i].param] = true; doctorValue[(size_t) ch[i].param] = ch[i].value; }
}

void ApothecaryAudioProcessor::applyFix (int issueIndex)
{
    const Verdict& vd = tracker.current();
    if (issueIndex < 0 || issueIndex >= vd.n || ! vd.issue[issueIndex].hasFix) return;
    const Issue is = vd.issue[issueIndex];
    ParamChange old[12];
    for (int i = 0; i < is.fix.n; ++i) { old[i].param = is.fix.ch[i].param; old[i].value = value (is.fix.ch[i].param); }
    setParams (is.fix.ch, is.fix.n);
    noteFix (is.fix.ch, is.fix.n);
    tracker.fixApplied (is.kind, is.amount, old, is.fix.n, false);
}

const juce::String ApothecaryAudioProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, kNumPresets) ? juce::String (kPresets[index].name) : juce::String();
}

void ApothecaryAudioProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, kNumPresets)) return;
    float cur[kNumParams], v[kNumParams];
    currentValues (cur);
    presetValues (index, cur, v);
    ParamChange ch[kNumParams];
    for (int p = 0; p < kNumParams; ++p) { ch[p].param = p; ch[p].value = v[p]; }
    applying.store (true); // the preset's own spec values stand
    setParams (ch, kNumParams);
    lastSpec = (int) v[pSpec];
    applying.store (false);
    currentPreset.store (index);
    editorState.userPreset.clear();
}

bool ApothecaryAudioProcessor::userPresetMenu (int r, juce::Component& owner, std::function<void()> changed)
{
    juce::StringArray ids;   // what a preset holds: as the factory presets, not Bypass, Auto Doctor or Context
    for (int p = 0; p < kNumParams; ++p) if (! presetSkips (p)) ids.add (kParams[p].id);
    const sk::extra::ParamSet set { apvts, ids };
    applying.store (true);   // a loaded preset's own spec values stand (a save or delete writes nothing)
    const bool ours = sk::extra::handleMenu (r, 1000, owner, userPresets, set, editorState.userPreset, std::move (changed));
    lastSpec = (int) raw[(size_t) pSpec]->load();
    applying.store (false);
    return ours;
}

void ApothecaryAudioProcessor::parameterChanged (const juce::String&, float)
{
    if (loading.load() || applying.load()) return;
    triggerAsyncUpdate();
}

// A spec choice writes its target / ceiling / max LRA / LFE ceiling; editing one of those flips to Custom.
void ApothecaryAudioProcessor::handleAsyncUpdate()
{
    if (loading.load()) return;
    auto setParam = [this] (int p, float x)
    {
        if (auto* q = apvts.getParameter (kParams[p].id))
        {
            const float n01 = q->convertTo0to1 (x);
            if (std::abs (q->getValue() - n01) > 1.0e-6f) { q->beginChangeGesture(); q->setValueNotifyingHost (n01); q->endChangeGesture(); }
        }
    };
    // Context: "Measure reference now" takes the input's spectrum, then goes back to a real context
    if (value (pContext) > (float) kCtxReference + 0.5f)
    {
        applying.store (true);
        if (captureReference())
        {
            setParam (pContext, (float) kCtxReference);
            say ("Reference measured from the input: the doctor now judges against it");
        }
        else
        {
            setParam (pContext, (float) lastContext);
            say ("Play the reference track through the plugin for a few seconds, then measure");
        }
        applying.store (false);
    }
    lastContext = juce::jlimit (0, (int) kCtxReference, (int) std::lround (value (pContext)));

    const int s = juce::jlimit (0, (int) kNumSpecs - 1, (int) value (pSpec));
    applying.store (true);
    if (s != lastSpec)
    {
        lastSpec = s;
        if (s != kSpecCustom)
        {
            setParam (pTarget, kSpecs[s].target); setParam (pCeiling, kSpecs[s].ceiling);
            setParam (pMaxLra, kSpecs[s].maxLra); setParam (pSpecLfeCeil, kSpecs[s].lfeCeiling);
        }
    }
    else if (s != kSpecCustom)
    {
        if (std::abs (value (pTarget) - kSpecs[s].target) > 0.05f || std::abs (value (pCeiling) - kSpecs[s].ceiling) > 0.05f
            || std::abs (value (pMaxLra) - kSpecs[s].maxLra) > 0.05f || std::abs (value (pSpecLfeCeil) - kSpecs[s].lfeCeiling) > 0.05f)
        {
            lastSpec = (int) kSpecCustom;
            setParam (pSpec, (float) kSpecCustom);
        }
    }
    applying.store (false);
}

juce::AudioProcessorEditor* ApothecaryAudioProcessor::createEditor()
{
    return new ApothecaryWindow (*this);
}

void ApothecaryAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    apvts.state.setProperty ("tab", viewTab.load(), nullptr);
    apvts.state.setProperty ("toneGroup", viewGroup.load(), nullptr);
    sk::sa::saveState (apvts, editorState, currentPreset.load(), destData);
}

void ApothecaryAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    loading.store (true); // keep the saved values as they are: don't re-apply the spec
    cancelPendingUpdate();
    const int idx = sk::sa::loadState (apvts, editorState, data, sizeInBytes, kNumPresets);
    if (idx >= 0) currentPreset.store (idx);
    lastSpec = (int) value (pSpec);
    lastContext = juce::jlimit (0, (int) kCtxReference, (int) std::lround (value (pContext)));
    restoreReference();
    viewTab.store ((int) apvts.state.getProperty ("tab", 0));   // sessions from before 1.11 have neither
    viewGroup.store ((int) apvts.state.getProperty ("toneGroup", 0));
    forgetFix.store (true);
    applyLatency();
    loading.store (false);
}

SK_STANDALONE_ENTRY (ApothecaryAudioProcessor)
