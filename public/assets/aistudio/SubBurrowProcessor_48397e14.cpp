#include "SubBurrowProcessor.h"
#include "SubBurrowEditor.h"

SubBurrowAudioProcessor::SubBurrowAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if JucePlugin_IsSynth
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                      #else
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                      #endif
                     #endif
                       ),
       apvts (*this, nullptr, "Parameters", SubBurrowParams::createParameterLayout())
#endif
{
}

SubBurrowAudioProcessor::~SubBurrowAudioProcessor()
{
}

void SubBurrowAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    dsp.prepare(sampleRate, samplesPerBlock);
}

void SubBurrowAudioProcessor::releaseResources()
{
}

bool SubBurrowAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

#if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
#endif

    return true;
}

void SubBurrowAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    float params[8];
    params[0] = *apvts.getRawParameterValue("subWeight");
    params[1] = *apvts.getRawParameterValue("rumbleFreq");
    params[2] = *apvts.getRawParameterValue("scratchDensity");
    params[3] = *apvts.getRawParameterValue("scratchMix");
    params[4] = *apvts.getRawParameterValue("barkFormant");
    params[5] = *apvts.getRawParameterValue("barkSens");
    params[6] = *apvts.getRawParameterValue("grittiness");
    params[7] = *apvts.getRawParameterValue("outputGain");

    dsp.process(buffer, params);
}

juce::AudioProcessorEditor* SubBurrowAudioProcessor::createEditor()
{
    return new SubBurrowAudioProcessorEditor (*this);
}

void SubBurrowAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void SubBurrowAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState.get() != nullptr)
        if (xmlState->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SubBurrowAudioProcessor();
}
