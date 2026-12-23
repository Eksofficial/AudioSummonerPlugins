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

    // Wet Only (replaces Delta Solo, 1.12): hear only the processed signal, with no dry in it, whatever Mix says (not a preset value, so presets leave it alone)
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "wetonly", 1 }, "Wet Only", false));

    // Match Loudness (1.10): hold the output at the loudness of the original, downwards only (not a preset value either)
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "match", 1 }, "Match Loudness", false));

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
    static const char* noSignals[1] = { nullptr };
    link = std::make_unique<sk::link::LinkSide> (*this, apvts, "Matterize", linkParams(), mz::kNumParams, noSignals, 0);
    wetOnlyParam = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter ("wetonly"));
    matchParam = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter ("match"));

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

void MatterizeAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int maxBlock = juce::jmax (1, samplesPerBlock);

    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        2, osOrder, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
    oversampler->initProcessing ((size_t) maxBlock);

    const int osLatency = juce::roundToInt (oversampler->getLatencyInSamples());
    core.prepare (sampleRate * (1 << osOrder), 1 << osOrder);
    output.prepare (sampleRate, osLatency);
    match.prepare (sampleRate);
    setLatencySamples (osLatency + output.getLookahead());

    work.setSize (2, maxBlock);
    dryCopy.setSize (2, maxBlock);

    displayRate.store (sampleRate);
    wetSmooth.reset (sampleRate, 0.015);
    wetOnlySmooth.reset (sampleRate, 0.010);
    wetOnlySmooth.setCurrentAndTargetValue (wetOnlyParam != nullptr && wetOnlyParam->get() ? 1.0f : 0.0f);
    wetSmooth.setCurrentAndTargetValue (bypassParam != nullptr && bypassParam->get() ? 0.0f : 1.0f);
}

void MatterizeAudioProcessor::clearAudio()
{
    if (oversampler != nullptr) oversampler->reset();
    core.reset();
    output.reset();
}

void MatterizeAudioProcessor::processInner (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = buffer.getNumChannels();
    const int n     = buffer.getNumSamples();
    if (numCh < 1 || n < 1 || oversampler == nullptr)
        return;

    if (n > work.getNumSamples())
    {
        // Host sent a bigger block than announced: process it in pieces.
        int done = 0;
        while (done < n)
        {
            const int len = juce::jmin (work.getNumSamples(), n - done);
            juce::AudioBuffer<float> part (buffer.getArrayOfWritePointers(), numCh, done, len);
            juce::MidiBuffer none;
            processInner (part, none);
            done += len;
        }
        return;
    }

    float v[mz::kNumParams];
    for (int i = 0; i < mz::kNumParams; ++i)
        v[i] = raw[(size_t) i]->load();
    if (linkActive && link != nullptr)
    {
        // Summoner Link: the engine gets the host's values plus Puppeteer's offsets (processLinked cuts the block in 32s)
        float vm[mz::kNumParams];
        link->target.modulate (v, vm, linkPos);
        for (int i = 0; i < mz::kNumParams; ++i) v[i] = vm[i];
        linkPos += n;
    }

    core.setParams (v);
    output.setParams (v);
    wetSmooth.setTargetValue (bypassParam != nullptr && bypassParam->get() ? 0.0f : 1.0f);
    wetOnlySmooth.setTargetValue (wetOnlyParam != nullptr && wetOnlyParam->get() ? 1.0f : 0.0f);
    match.setOn (matchParam != nullptr && matchParam->get());

    // Stereo working copy (mono input is duplicated)
    for (int ch = 0; ch < 2; ++ch)
    {
        const int src = juce::jmin (ch, numCh - 1);
        work.copyFrom (ch, 0, buffer, src, 0, n);
        dryCopy.copyFrom (ch, 0, buffer, src, 0, n);
        // a NaN or Inf from the plugin before this one would stay in every filter, the oversampler and the limiter for good
        for (auto* w : { work.getWritePointer (ch), dryCopy.getWritePointer (ch) })
            for (int i = 0; i < n; ++i)
                if (! std::isfinite (w[i])) w[i] = 0.0f;
    }

    // Oversampled core
    juce::dsp::AudioBlock<float> block (work.getArrayOfWritePointers(), 2, (size_t) n);
    auto up = oversampler->processSamplesUp (block);
    float* ul = up.getChannelPointer (0);
    float* ur = up.getChannelPointer (1);
    const int un = (int) up.getNumSamples();

    for (int i = 0; i < un; ++i)
    {
        double l = ul[i], r = ur[i];
        core.process (l, r);
        if (! std::isfinite (l) || ! std::isfinite (r)) { core.reset(); l = r = 0.0; }   // state went bad: start clean, never stay silent
        ul[i] = (float) l;
        ur[i] = (float) r;
    }

    oversampler->processSamplesDown (block);

    // Limiter, tame, dry/wet and bypass at the normal rate
    float* l = buffer.getWritePointer (0);
    float* r = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
    const float* wl = work.getReadPointer (0);
    const float* wr = work.getReadPointer (1);
    const float* dl = dryCopy.getReadPointer (0);
    const float* dr = dryCopy.getReadPointer (1);

    int pos = ringPos.load (std::memory_order_relaxed);

    for (int i = 0; i < n; ++i)
    {
        double ol, orr, adl, adr;
        output.process (wl[i], wr[i], dl[i], dr[i], ol, orr, adl, adr);
        match.process (adl, adr, ol, orr);   // Match Loudness: the output at the loudness of the original (downwards only); off, it does nothing

        const double w = wetSmooth.getNextValue();
        const double fl = adl + (ol - adl) * w;
        const double fr = adr + (orr - adr) * w;
        const double d = wetOnlySmooth.getNextValue();   // Wet Only: the processed signal alone, at the same Match gain (a crossfade, so no click); Bypass still wins
        const double mg = match.gain();
        const double tl = adl + (output.wetL * mg - adl) * w;
        const double tr = adr + (output.wetR * mg - adr) * w;

        l[i] = (float) (fl + d * (tl - fl));
        if (r != nullptr) r[i] = (float) (fr + d * (tr - fr));

        inRing[(size_t) (pos & (ringSize - 1))]  = 0.5f * (dl[i] + dr[i]);
        outRing[(size_t) (pos & (ringSize - 1))] = (float) (0.5 * (fl + fr));
        ++pos;
    }

    ringPos.store (pos, std::memory_order_release);

    bandGain[0].store ((float) core.minGainLo);
    bandGain[1].store ((float) core.minGainMid);
    bandGain[2].store ((float) core.minGainHigh);
    bandGain[3].store ((float) output.minGain);
    matchDb.store ((float) match.gainDb);
    core.resetMeters();
    output.minGain = 1.0;
}

const sk::ParamInfo* MatterizeAudioProcessor::linkParams()
{
    static sk::ParamInfo t[mz::kNumParams];
    static bool done = false;
    if (! done)
    {
        for (int i = 0; i < mz::kNumParams; ++i)
        {
            const auto& p = mz::kParams[i];
            t[i] = sk::cont (p.id, p.name, p.lo, p.hi, 0.01f, p.def, p.decimals, p.unit, p.centre > p.lo && p.centre < p.hi ? p.centre : 0.0f);
        }
        done = true;
    }
    return t;
}

void MatterizeAudioProcessor::processLinked (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const int n = buffer.getNumSamples();
    linkActive = false;
    if (link != nullptr && n > 0)
    {
        bool playing = false; double bpm = 120.0, ppq = 0.0;
        if (auto* ph = getPlayHead())
            if (const auto pos = ph->getPosition())
            {
                playing = pos->getIsPlaying();
                if (const auto b = pos->getBpm()) bpm = *b;
                if (const auto q = pos->getPpqPosition()) ppq = *q;
            }
        linkActive = link->target.beginBlock (getSampleRate(), playing, bpm, ppq);
    }
    const float inPk = n > 0 ? buffer.getMagnitude (0, n) : 0.0f;
    if (! linkActive)
        processInner (buffer, midi);
    else
    {
        // new values every 32 samples while a thread moves it
        linkPos = 0;
        const int numCh = buffer.getNumChannels();
        for (int done = 0; done < n; )
        {
            const int len = juce::jmin (sk::link::kSub, n - done);
            juce::AudioBuffer<float> part (buffer.getArrayOfWritePointers(), numCh, done, len);
            juce::MidiBuffer none;
            processInner (part, none);
            done += len;
        }
        link->target.endBlock (n);
    }
    if (link != nullptr && n > 0)
    {
        const float fall = (float) n / (float) juce::jmax (1.0, getSampleRate());
        auto lvl = [] (float pk) { return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (pk, -100.0f) + 60.0f) / 60.0f); };
        linkLvlIn = juce::jmax (lvl (inPk), linkLvlIn - fall);
        linkLvlOut = juce::jmax (lvl (buffer.getMagnitude (0, n)), linkLvlOut - fall);
        link->target.publish (linkLvlIn, linkLvlOut, nullptr);
    }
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
    editorState.userPreset.clear();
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
    return new sk::extra::ScaledWindow (*this, std::make_unique<MatterizeAudioProcessorEditor> (*this),
                                        MatterizeAudioProcessorEditor::designW, MatterizeAudioProcessorEditor::designH, editorState.uiScale);
}

void MatterizeAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    apvts.state.setProperty ("preset", currentPreset.load(), nullptr);
    auto state = apvts.copyState();
    editorState.save (state);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void MatterizeAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));

    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        editorState.load (tree);
        apvts.replaceState (tree);
        currentPreset.store ((int) apvts.state.getProperty ("preset", 0));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MatterizeAudioProcessor();
}
