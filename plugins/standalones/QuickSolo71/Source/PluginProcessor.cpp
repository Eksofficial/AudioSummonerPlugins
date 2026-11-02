#include "PluginProcessor.h"
#include "PluginEditor.h"

const char* QuickSolo71AudioProcessor::channelNames[QuickSolo71AudioProcessor::numCh] =
    { "L", "R", "C", "LFE", "Lb", "Rb", "Ls", "Rs" };

juce::AudioProcessorValueTreeState::ParameterLayout QuickSolo71AudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (int i = 0; i < numCh; ++i)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { "solo" + juce::String (i), 1 },
            juce::String ("Solo ") + channelNames[i],
            false));
    }

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "exclusive", 1 },
        "Exclusive Click Mode",
        false));   // default: click adds / removes channels (Shift+click = solo only that one)

    return layout;
}

QuickSolo71AudioProcessor::QuickSolo71AudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::discreteChannels (8), true)
                          .withOutput ("Output", juce::AudioChannelSet::discreteChannels (8), true)),
      apvts (*this, nullptr, "QuickSolo71", createParameterLayout())
{
    for (int i = 0; i < numCh; ++i)
    {
        soloRaw[(size_t) i] = apvts.getRawParameterValue ("solo" + juce::String (i));
        meters[(size_t) i].store (0.0f);
    }

    exclusiveRaw = apvts.getRawParameterValue ("exclusive");
}

bool QuickSolo71AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Accept any 8-channel layout (7.1 or discrete), same on input and output.
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    return in == out && in.size() == numCh;
}

void QuickSolo71AudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    const bool any = anySoloActive();
    for (int i = 0; i < numCh; ++i)
    {
        gains[(size_t) i].reset (currentSampleRate, 0.004);   // ~4 ms fades
        gains[(size_t) i].setCurrentAndTargetValue (targetFor (i, any));
        meters[(size_t) i].store (0.0f);
    }
}

void QuickSolo71AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int chans = juce::jmin (numCh, buffer.getNumChannels());
    const bool any = anySoloActive();

    const float meterDecay = std::exp (-(float) numSamples / (0.4f * (float) currentSampleRate));

    for (int ch = 0; ch < chans; ++ch)
    {
        auto& g = gains[(size_t) ch];
        g.setTargetValue (targetFor (ch, any));

        if (g.isSmoothing())
        {
            auto* data = buffer.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
                data[i] *= g.getNextValue();
        }
        else
        {
            const float gain = g.getTargetValue();
            if (gain != 1.0f)
                buffer.applyGain (ch, 0, numSamples, gain);
        }

        const float peak = buffer.getMagnitude (ch, 0, numSamples);
        const float held = meters[(size_t) ch].load() * meterDecay;
        meters[(size_t) ch].store (juce::jmax (peak, held));
    }
}

// ---------------------------------------------------------------------------

bool QuickSolo71AudioProcessor::isSoloed (int ch) const
{
    return soloRaw[(size_t) ch]->load() > 0.5f;
}

bool QuickSolo71AudioProcessor::isExclusiveMode() const
{
    return exclusiveRaw->load() > 0.5f;
}

bool QuickSolo71AudioProcessor::anySoloActive() const
{
    for (int i = 0; i < numCh; ++i)
        if (isSoloed (i))
            return true;
    return false;
}

void QuickSolo71AudioProcessor::setSolo (int ch, bool on)
{
    if (auto* p = apvts.getParameter ("solo" + juce::String (ch)))
    {
        const float v = on ? 1.0f : 0.0f;
        if (p->getValue() != v)
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (v);
            p->endChangeGesture();
        }
    }
}

void QuickSolo71AudioProcessor::pressChannel (int ch, bool invertMode)
{
    if (ch < 0 || ch >= numCh)
        return;

    bool multi = ! isExclusiveMode();
    if (invertMode)
        multi = ! multi;

    if (multi)
    {
        setSolo (ch, ! isSoloed (ch));
    }
    else
    {
        int nSolo = 0;
        for (int i = 0; i < numCh; ++i)
            if (isSoloed (i))
                ++nSolo;

        const bool wasOnly = isSoloed (ch) && nSolo == 1;

        for (int i = 0; i < numCh; ++i)
            setSolo (i, ! wasOnly && i == ch);
    }
}

void QuickSolo71AudioProcessor::clearAllSolos()
{
    for (int i = 0; i < numCh; ++i)
        setSolo (i, false);
}

void QuickSolo71AudioProcessor::toggleMode()
{
    if (auto* p = apvts.getParameter ("exclusive"))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (isExclusiveMode() ? 0.0f : 1.0f);
        p->endChangeGesture();
    }
}

// ---------------------------------------------------------------------------

juce::AudioProcessorEditor* QuickSolo71AudioProcessor::createEditor()
{
    return new QuickSolo71AudioProcessorEditor (*this);
}

void QuickSolo71AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("uiW", uiW, nullptr);
    state.setProperty ("uiH", uiH, nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void QuickSolo71AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));

    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        uiW = juce::jlimit (420, 1400, (int) tree.getProperty ("uiW", 540));
        uiH = juce::jlimit (200, 700, (int) tree.getProperty ("uiH", 244));
        tree.removeProperty ("uiW", nullptr);
        tree.removeProperty ("uiH", nullptr);
        apvts.replaceState (tree);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new QuickSolo71AudioProcessor();
}
