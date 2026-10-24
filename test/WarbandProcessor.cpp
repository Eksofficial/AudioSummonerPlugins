#include "WarbandProcessor.h"
#include "WarbandEditor.h"

namespace
{
    // Skewed ranges make the useful part of a few sliders easier to reach.
    float skewCentreFor (const juce::String& id)
    {
        if (id == "size")     return 32.0f;
        if (id == "distance") return 50.0f;
        if (id == "timing")   return 300.0f;
        if (id == "decay")    return 1.6f;
        return 0.0f;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout WarbandAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (int i = 0; i < wb::kNumParams; ++i)
    {
        const auto& p = wb::kParams[i];

        if (p.kind == 1)
        {
            layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { p.id, 1 }, p.name, p.def > 0.5f));
        }
        else if (p.kind == 2)
        {
            juce::StringArray names;
            for (auto* n : wb::kShapeNames) names.add (n);
            layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { p.id, 1 }, p.name, names, (int) p.def));
        }
        else
        {
            juce::NormalisableRange<float> range (p.lo, p.hi, p.step >= 1.0f ? 1.0f : 0.01f);
            const float centre = skewCentreFor (p.id);
            if (centre > p.lo && centre < p.hi)
                range.setSkewForCentre (centre);

            layout.add (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { p.id, 1 }, p.name, range, p.def,
                juce::AudioParameterFloatAttributes().withLabel (p.unit)));
        }
    }

    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));
    return layout;
}

WarbandAudioProcessor::WarbandAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Warband", createParameterLayout())
{
    for (int i = 0; i < wb::kNumParams; ++i)
        raw[(size_t) i] = apvts.getRawParameterValue (wb::kParams[i].id);

    bypassParam = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter ("bypass"));

    for (auto& e : inEnv)  e.store (0.0f);
    for (auto& e : outEnv) e.store (0.0f);
}

bool WarbandAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    const auto& in  = layouts.getMainInputChannelSet();
    return out == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

const juce::String WarbandAudioProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, wb::kNumPresets) ? juce::String (wb::kPresets[index].name) : juce::String();
}

void WarbandAudioProcessor::prepareToPlay (double sampleRate, int)
{
    dsp.prepare (sampleRate);
    dsp.regenerate (currentSeed);
    latency = dsp.getLatencySamples();
    setLatencySamples (latency);

    dryDelay.assign ((size_t) (2 * (latency + 1)), 0.0f);
    dryPos = 0;

    wetSmooth.reset (sampleRate, 0.02);
    wetSmooth.setCurrentAndTargetValue (bypassParam != nullptr && bypassParam->get() ? 0.0f : 1.0f);

    hop = juce::jmax (1, (int) (sampleRate / 100.0));
    hopPos = 0;
}

void WarbandAudioProcessor::reroll()
{
    pendingSeed.store ((unsigned int) juce::Random::getSystemRandom().nextInt (0x7fffffff) | 1u);
}

void WarbandAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    const int inCh = getTotalNumInputChannels();
    if (n < 1 || buffer.getNumChannels() < 2)
        return;

    if (const auto s = pendingSeed.exchange (0u); s != 0u)
    {
        currentSeed = s;
        dsp.regenerate (s);
    }

    float v[wb::kNumParams];
    for (int i = 0; i < wb::kNumParams; ++i)
        v[i] = raw[(size_t) i]->load();
    dsp.setParams (v);

    wetSmooth.setTargetValue (bypassParam != nullptr && bypassParam->get() ? 0.0f : 1.0f);

    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);
    const int dn = latency + 1;

    for (int i = 0; i < n; ++i)
    {
        const float inL = l[i];
        const float inR = inCh > 1 ? r[i] : inL;

        double ol = inL, orr = inR;
        dsp.process (ol, orr);

        // bypass crossfade against the dry signal delayed to match
        dryDelay[(size_t) (2 * dryPos)]     = inL;
        dryDelay[(size_t) (2 * dryPos + 1)] = inR;
        const int rd = (dryPos + 1) % dn;
        const float dL = dryDelay[(size_t) (2 * rd)];
        const float dR = dryDelay[(size_t) (2 * rd + 1)];
        if (++dryPos >= dn) dryPos = 0;

        const float w = wetSmooth.getNextValue();
        l[i] = dL + ((float) ol - dL) * w;
        r[i] = dR + ((float) orr - dR) * w;

        hopIn  = juce::jmax (hopIn, std::abs (inL), std::abs (inR));
        hopOut = juce::jmax (hopOut, std::abs (l[i]), std::abs (r[i]));
        if (++hopPos >= hop)
        {
            const int f = envCount.load (std::memory_order_relaxed);
            inEnv[(size_t) (f & (envFrames - 1))].store (hopIn, std::memory_order_relaxed);
            outEnv[(size_t) (f & (envFrames - 1))].store (hopOut, std::memory_order_relaxed);
            envCount.store (f + 1, std::memory_order_release);
            hopPos = 0;
            hopIn = hopOut = 0.0f;
        }
    }

    dsp.outLevel = 0.0;

    if (const juce::SpinLock::ScopedTryLockType lock (viewLock); lock.isLocked())
    {
        dsp.fillView (view);
        viewValid = true;
    }
}

bool WarbandAudioProcessor::copyVoices (std::array<VoiceView, wb::WarbandDsp::NV>& dest) const
{
    const juce::SpinLock::ScopedLockType lock (viewLock);
    if (! viewValid)
        return false;
    dest = view;
    return true;
}

void WarbandAudioProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, wb::kNumPresets))
        return;

    const auto& preset = wb::kPresets[index];

    for (int i = 0; i < wb::kNumParams; ++i)
    {
        if (i == wb::pCeiling)
            continue;

        if (auto* p = apvts.getParameter (wb::kParams[i].id))
            p->setValueNotifyingHost (p->convertTo0to1 (preset.v[i]));
    }

    currentPreset.store (index);
    apvts.state.setProperty ("preset", index, nullptr);
}

bool WarbandAudioProcessor::presetIsEdited() const
{
    const int idx = currentPreset.load();
    if (! juce::isPositiveAndBelow (idx, wb::kNumPresets))
        return true;

    for (int i = 0; i < wb::kNumParams; ++i)
    {
        if (i == wb::pCeiling)
            continue;
        const float span = wb::kParams[i].hi - wb::kParams[i].lo;
        if (std::abs (raw[(size_t) i]->load() - wb::kPresets[idx].v[i]) > span * 0.002f)
            return true;
    }
    return false;
}

juce::AudioProcessorEditor* WarbandAudioProcessor::createEditor()
{
    return new WarbandAudioProcessorEditor (*this);
}

void WarbandAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    apvts.state.setProperty ("preset", currentPreset.load(), nullptr);
    apvts.state.setProperty ("seed", (int) currentSeed, nullptr);
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void WarbandAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));

    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
        currentPreset.store ((int) apvts.state.getProperty ("preset", 0));
        const int s = (int) apvts.state.getProperty ("seed", 0);
        if (s != 0)
        {
            currentSeed = (unsigned int) s;
            pendingSeed.store ((unsigned int) s);
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WarbandAudioProcessor();
}
