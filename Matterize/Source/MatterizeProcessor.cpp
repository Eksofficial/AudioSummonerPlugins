#include "MatterizeProcessor.h"
#include "MatterizeEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout MatterizeAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (int i = 0; i < mz::kNumParams; ++i)
    {
        const auto& p = mz::kParams[i];

        juce::NormalisableRange<float> range (p.lo, p.hi, 0.01f);
        if (p.centre > p.lo && p.centre < p.hi)
            range.setSkewForCentre (p.centre);

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { p.id, 1 }, p.name, range, p.def,
            juce::AudioParameterFloatAttributes().withLabel (p.unit)));
    }

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "bypass", 1 }, "Bypass", false));

    return layout;
}

MatterizeAudioProcessor::MatterizeAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Matterize", createParameterLayout())
{
    for (int i = 0; i < mz::kNumParams; ++i)
        raw[(size_t) i] = apvts.getRawParameterValue (mz::kParams[i].id);

    bypassParam = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter ("bypass"));

    for (auto& g : bandGain)
        g.store (1.0f);
}

bool MatterizeAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    return in == out && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

const juce::String MatterizeAudioProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, mz::kNumPresets) ? juce::String (mz::kPresets[index].name) : juce::String();
}

void MatterizeAudioProcessor::prepareToPlay (double sampleRate, int)
{
    dsp.prepare (sampleRate);
    displayRate.store (sampleRate);
    wetSmooth.reset (sampleRate, 0.015);
    wetSmooth.setCurrentAndTargetValue (bypassParam != nullptr && bypassParam->get() ? 0.0f : 1.0f);
}

void MatterizeAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = buffer.getNumChannels();
    const int n     = buffer.getNumSamples();
    if (numCh < 1 || n < 1)
        return;

    float v[mz::kNumParams];
    for (int i = 0; i < mz::kNumParams; ++i)
        v[i] = raw[(size_t) i]->load();

    dsp.setParams (v);
    wetSmooth.setTargetValue (bypassParam != nullptr && bypassParam->get() ? 0.0f : 1.0f);

    float* l = buffer.getWritePointer (0);
    float* r = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    int pos = ringPos.load (std::memory_order_relaxed);

    for (int i = 0; i < n; ++i)
    {
        const double dryL = l[i];
        const double dryR = r != nullptr ? (double) r[i] : dryL;

        double wl = dryL, wr = dryR;
        dsp.process (wl, wr);

        const double w = wetSmooth.getNextValue();
        const double ol = dryL + (wl - dryL) * w;
        const double orr = dryR + (wr - dryR) * w;

        l[i] = (float) ol;
        if (r != nullptr)
            r[i] = (float) orr;

        inRing[(size_t) (pos & (ringSize - 1))]  = (float) (0.5 * (dryL + dryR));
        outRing[(size_t) (pos & (ringSize - 1))] = (float) (0.5 * (ol + orr));
        ++pos;
    }

    ringPos.store (pos, std::memory_order_release);

    bandGain[0].store ((float) dsp.minGainLo);
    bandGain[1].store ((float) dsp.minGainMid);
    bandGain[2].store ((float) dsp.minGainHigh);
    bandGain[3].store ((float) dsp.minGainLimiter);
    dsp.resetMeters();
}

void MatterizeAudioProcessor::copyRecent (bool output, float* dest, int count) const
{
    const int end = ringPos.load (std::memory_order_acquire);
    const auto& ring = output ? outRing : inRing;

    for (int i = 0; i < count; ++i)
        dest[i] = ring[(size_t) ((end - count + i) & (ringSize - 1))];
}

void MatterizeAudioProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, mz::kNumPresets))
        return;

    const auto& preset = mz::kPresets[index];

    for (int i = 0; i < mz::kNumParams; ++i)
        if (auto* p = apvts.getParameter (mz::kParams[i].id))
            p->setValueNotifyingHost (p->convertTo0to1 (preset.v[i]));

    currentPreset.store (index);
    apvts.state.setProperty ("preset", index, nullptr);
}

bool MatterizeAudioProcessor::presetIsEdited() const
{
    const int idx = currentPreset.load();
    if (! juce::isPositiveAndBelow (idx, mz::kNumPresets))
        return true;

    for (int i = 0; i < mz::kNumParams; ++i)
    {
        const float span = mz::kParams[i].hi - mz::kParams[i].lo;
        if (std::abs (raw[(size_t) i]->load() - mz::kPresets[idx].v[i]) > span * 0.002f)
            return true;
    }

    return false;
}

juce::AudioProcessorEditor* MatterizeAudioProcessor::createEditor()
{
    return new MatterizeAudioProcessorEditor (*this);
}

void MatterizeAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    apvts.state.setProperty ("preset", currentPreset.load(), nullptr);
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void MatterizeAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));

    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
        currentPreset.store ((int) apvts.state.getProperty ("preset", 0));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MatterizeAudioProcessor();
}
