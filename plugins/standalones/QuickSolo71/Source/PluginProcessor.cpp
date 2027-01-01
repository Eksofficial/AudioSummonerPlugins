#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>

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

    for (int i = 0; i < numCh; ++i)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { "mute" + juce::String (i), 1 },
            juce::String ("Mute ") + channelNames[i],
            false));
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { "trim" + juce::String (i), 1 },
            juce::String ("Trim ") + channelNames[i],
            juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")));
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
      apvts (*this, &undoManager, "QuickSolo71", createParameterLayout())
{
    for (int i = 0; i < numCh; ++i)
    {
        soloRaw[(size_t) i] = apvts.getRawParameterValue ("solo" + juce::String (i));
        muteRaw[(size_t) i] = apvts.getRawParameterValue ("mute" + juce::String (i));
        trimRaw[(size_t) i] = apvts.getRawParameterValue ("trim" + juce::String (i));
        meters[(size_t) i].store (0.0f);
        holds[(size_t) i].store (0.0f);
        clips[(size_t) i].store (false);
    }

    undoManager.setMaxNumberOfStoredUnits (100000, 50);
    exclusiveRaw = apvts.getRawParameterValue ("exclusive");
}

bool QuickSolo71AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // quad (4), 5.1 (6) or 7.1 (8, or any 8-channel layout), same on input and output.
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    return in == out && (in.size() == numCh || in.size() == 6 || in.size() == 4);
}

void QuickSolo71AudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    chanCount.store (countFor (getTotalNumInputChannels()));

    const bool any = anySoloActive();
    for (int i = 0; i < numCh; ++i)
    {
        gains[(size_t) i].reset (currentSampleRate, 0.004);   // ~4 ms fades
        gains[(size_t) i].setCurrentAndTargetValue (targetFor (i, any));
        meters[(size_t) i].store (0.0f);
        holds[(size_t) i].store (0.0f);
        holdLeft[(size_t) i] = 0;
    }
}

void QuickSolo71AudioProcessor::processInner (juce::AudioBuffer<float>& buffer)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int chans = juce::jmin (numCh, buffer.getNumChannels());
    chanCount.store (countFor (buffer.getNumChannels()));
    const bool any = anySoloActive();

    const float meterDecay = std::exp (-(float) numSamples / (0.4f * (float) currentSampleRate));

    for (int ch = 0; ch < chans; ++ch)
    {
        // meters read the input, so a channel that is silenced by a solo or a mute still shows what is on it
        float peak = buffer.getMagnitude (ch, 0, numSamples);
        if (! std::isfinite (peak)) peak = 0.0f;   // one infinite sample kept the meter full for good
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

        const float held = meters[(size_t) ch].load() * meterDecay;
        meters[(size_t) ch].store (juce::jmax (peak, held));

        // peak hold: stays 1.5 s, then falls with the meter; clip latches until reset
        auto& hl = holdLeft[(size_t) ch];
        float hv = holds[(size_t) ch].load();
        if (peak >= hv) { hv = peak; hl = (int) (1.5 * currentSampleRate); }
        else if (hl > 0) hl -= numSamples;
        else hv *= meterDecay;
        holds[(size_t) ch].store (hv);
        if (peak >= 1.0f) clips[(size_t) ch].store (true);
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
    for (int i = 0; i < channelCount(); ++i)   // a solo left on a channel this track does not have does not silence the rest
        if (isSoloed (i))
            return true;
    return false;
}

void QuickSolo71AudioProcessor::resetClips()
{
    for (auto& c : clips) c.store (false);
}

bool QuickSolo71AudioProcessor::isMuted (int ch) const
{
    return muteRaw[(size_t) ch]->load() > 0.5f;
}

void QuickSolo71AudioProcessor::toggleMute (int ch)
{
    undoManager.beginNewTransaction ("Mute");
    if (auto* p = apvts.getParameter ("mute" + juce::String (ch)))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (isMuted (ch) ? 0.0f : 1.0f);
        p->endChangeGesture();
    }
}

float QuickSolo71AudioProcessor::getTrimDb (int ch) const
{
    return trimRaw[(size_t) ch]->load();
}

void QuickSolo71AudioProcessor::setTrimDb (int ch, float db)
{
    if (auto* p = apvts.getParameter ("trim" + juce::String (ch)))
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (now - lastTrimTick > 600) undoManager.beginNewTransaction ("Trim");   // a wheel turn is one undo step
        lastTrimTick = now;
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (-12.0f, 12.0f, db)));
        p->endChangeGesture();
    }
}

void QuickSolo71AudioProcessor::soloGroup (const std::vector<int>& chans, bool add)
{
    undoManager.beginNewTransaction ("Solo group");
    bool exact = true;
    for (int i = 0; i < numCh; ++i)
        if (isSoloed (i) != (std::find (chans.begin(), chans.end(), i) != chans.end()))
            exact = false;

    if (add)
    {
        for (int ch : chans) setSolo (ch, true);
        return;
    }
    for (int i = 0; i < numCh; ++i)       // pressing the same group again clears it
        setSolo (i, ! exact && std::find (chans.begin(), chans.end(), i) != chans.end());
}

juce::String QuickSolo71AudioProcessor::getLabel (int ch) const
{
    const auto s = apvts.state.getProperty ("label" + juce::String (ch), {}).toString();
    return s.isNotEmpty() ? s : defaultName (ch);
}

void QuickSolo71AudioProcessor::setLabel (int ch, const juce::String& name)
{
    const auto n = name.trim().substring (0, 8);
    apvts.state.setProperty ("label" + juce::String (ch),
                             n == defaultName (ch) ? juce::String() : n, nullptr);
}

juce::String QuickSolo71AudioProcessor::defaultName (int ch) const
{
    if (channelCount() == 4 && (ch == 2 || ch == 3)) return ch == 2 ? "Ls" : "Rs";   // quad: L R Ls Rs (1.5.0; it used to be taken for 5.1 and showed C and LFE)
    if (channelCount() < numCh && (ch == 4 || ch == 5)) return ch == 4 ? "Ls" : "Rs";   // 5.1: the surrounds sit where 7.1 has the backs
    return channelNames[ch];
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
    if (ch < 0 || ch >= channelCount())
        return;

    undoManager.beginNewTransaction ("Solo");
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
        for (int i = 0; i < channelCount(); ++i)   // (not a solo left on a channel this track does not have)
            if (isSoloed (i))
                ++nSolo;

        const bool wasOnly = isSoloed (ch) && nSolo == 1;

        for (int i = 0; i < numCh; ++i)
            setSolo (i, ! wasOnly && i == ch);
    }
}

void QuickSolo71AudioProcessor::clearAllSolos()
{
    undoManager.beginNewTransaction ("Clear");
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
    state.setProperty ("userPresetName", userPreset, nullptr);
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
        userPreset = tree.getProperty ("userPresetName", "").toString();
        tree.removeProperty ("userPresetName", nullptr);
        apvts.replaceState (tree);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new QuickSolo71AudioProcessor();
}
