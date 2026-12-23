#include "DownmixProcessor.h"
#include "SummonerKit/SkGuard.h"
#include "SummonerKit/SkStandalone.h"
#include "DownmixEditor.h"
#include "DownmixPresets.h"
#include <cmath>

const char* DownmixCheckAudioProcessor::channelNames[DownmixCheckAudioProcessor::numCh] =
    { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };

const char* DownmixCheckAudioProcessor::presetNames[DownmixCheckAudioProcessor::numPresets] =
    { "Flat 7.1", "Check stereo", "Check mono", "Console 5.1", "Small speakers (bass managed)",
      "LFE safe", "Stereo, loud surrounds", "Stereo with LFE (normalised)",
      "Check quad (L R Ls Rs)", "Stereo, Dolby style", "Stereo, Lt/Rt matrix", "Stereo, dialogue first (custom)",
      "Mono, Dolby style", "Bass managed, 120 Hz", "Large speakers, 60 Hz", "No sub (LFE muted)",
      "Sub polarity check", "Cinema LFE guard", "Stereo, 6 dB headroom" };

namespace
{
    const char* const* presetIds = dmxpresets::ids;
    constexpr int nPresetIds = dmxpresets::nIds;
    const float (&presetValues)[dmxpresets::count][dmxpresets::nIds] = dmxpresets::values;
    static_assert (DownmixCheckAudioProcessor::numPresets == dmxpresets::count, "preset count");
}

juce::String DownmixCheckAudioProcessor::paramHelp (const juce::String& id) const
{
    if (id == "listenMode")     return "What you hear: the 7.1 as it is, or the 5.1, stereo, mono or quad (L R Ls Rs) fold-down. The analysis shows all five whichever you pick.";
    if (id == "coefSet")        return "How the centre and surrounds are folded: ITU (centre and sides at -3 dB, rears at -6 dB), Loud surrounds (-1.5 dB), Dolby style (surrounds at -6 dB), your own values, or the Lt/Rt matrix (Dolby Surround: the surrounds 90 degrees shifted and out of phase between Lt and Rt, so they cancel in mono).";
    if (id == "customCentreDb") return "Custom coefficients: how much of the centre goes into left and right in the fold-down. -60 turns it off.";
    if (id == "customSideDb")   return "Custom coefficients: how much of the side surrounds goes into the front pair. -60 turns it off.";
    if (id == "customRearDb")   return "Custom coefficients: how much of the rear surrounds is added to the sides before the fold. -60 turns it off.";
    if (id == "foldLfe")        return "Adds the LFE (after the guard) into the stereo and mono fold. Most downmixes leave it out, so this shows what it would add.";
    if (id == "lfeFoldDb")      return "Level of the LFE inside the stereo and mono fold (when Fold LFE is on).";
    if (id == "normalise")      return "Lowers the fold-down just enough that it can never clip, so you can compare it with the 7.1 at a safe level.";
    if (id == "bassMode")       return "Speakers: sends the lows of the seven main channels to the LFE (below the crossover) and removes them from the mains, as a bass-managed system does. Off: LFE is left alone.";
    if (id == "xoverHz")        return "Crossover frequency for bass management (60 to 120 Hz).";
    if (id == "lfeCeilingDb")   return "Maximum level of the LFE channel (look-ahead limiter). The meter shows how much it is turning down.";
    if (id == "lfeLowpass")     return "Low-passes the LFE at 120 Hz, the usual limit for that channel.";
    if (id == "lfePolarity")    return "Flips the polarity of the LFE, to check whether it fights the main speakers.";
    if (id == "lfeMute")        return "Silences the LFE, to hear what a system without a subwoofer would play.";
    if (id == "polL" || id == "polR" || id == "polC" || id == "polLs" || id == "polRs" || id == "polLsr" || id == "polRsr")
        return "Inverts this input channel before the fold-downs and the 7.1 you hear. Use it to repair a surround that was recorded out of phase: the doctor offers it for the pair that cancels.";
    if (id == "outputTrimDb")   return "Overall output level of what you hear.";
    if (id == "bypass")         return "Bypass: plays the plain 7.1 with the guard neutral. The analysis keeps running.";
    return {};
}

juce::AudioProcessorValueTreeState::ParameterLayout DownmixCheckAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&layout] (const char* id, const juce::String& name, float lo, float hi, float step, float def, const juce::String& unit)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (lo, hi, step), def,
            juce::AudioParameterFloatAttributes().withLabel (unit)));
    };
    auto addBool = [&layout] (const char* id, const juce::String& name, bool def)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
    };
    auto addChoice = [&layout] (const char* id, const juce::String& name, const juce::StringArray& items, int def)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    };

    addChoice ("listenMode", "Listen Mode", { "7.1", "5.1", "Stereo", "Mono", "Quad" }, dmx::listen71);
    addChoice ("coefSet", "Coefficient Set", { "ITU-R BS.775", "Loud surrounds", "Dolby style", "Custom", "Lt/Rt matrix" }, dmx::coefItu);
    addFloat ("customCentreDb", "Custom Centre", -60.0f, 6.0f, 0.1f, -3.0f, "dB");
    addFloat ("customSideDb",   "Custom Side",   -60.0f, 6.0f, 0.1f, -3.0f, "dB");
    addFloat ("customRearDb",   "Custom Rear",   -60.0f, 6.0f, 0.1f, -3.0f, "dB");
    addBool  ("foldLfe", "Fold LFE", false);
    addFloat ("lfeFoldDb", "LFE Fold Level", -30.0f, 10.0f, 0.1f, 0.0f, "dB");
    addBool  ("normalise", "Normalise", false);
    addChoice ("bassMode", "Bass Management", { "Off", "Speakers" }, dmx::bassOff);
    addFloat ("xoverHz", "Crossover", 60.0f, 120.0f, 1.0f, 80.0f, "Hz");
    addFloat ("lfeCeilingDb", "LFE Ceiling", -24.0f, 0.0f, 0.1f, -3.0f, "dB");
    addBool  ("lfeLowpass", "LFE Low-pass", false);
    addBool  ("lfePolarity", "LFE Polarity Invert", false);
    addBool  ("lfeMute", "LFE Mute", false);
    addBool  ("polL", "Invert L", false); addBool ("polR", "Invert R", false); addBool ("polC", "Invert C", false);
    addBool  ("polLs", "Invert Ls", false); addBool ("polRs", "Invert Rs", false); addBool ("polLsr", "Invert Lsr", false); addBool ("polRsr", "Invert Rsr", false);
    addFloat ("outputTrimDb", "Output Trim", -24.0f, 12.0f, 0.1f, 0.0f, "dB");
    addBool  ("bypass", "Bypass", false);

    return layout;
}

DownmixCheckAudioProcessor::DownmixCheckAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::create7point1(), true)
                          .withOutput ("Output", juce::AudioChannelSet::create7point1(), true)),
      apvts (*this, nullptr, "DownmixCheck", createParameterLayout())
{
    pListen    = apvts.getRawParameterValue ("listenMode");
    pCoef      = apvts.getRawParameterValue ("coefSet");
    pCustomC   = apvts.getRawParameterValue ("customCentreDb");
    pCustomS   = apvts.getRawParameterValue ("customSideDb");
    pCustomR   = apvts.getRawParameterValue ("customRearDb");
    pFoldLfe   = apvts.getRawParameterValue ("foldLfe");
    pLfeFold   = apvts.getRawParameterValue ("lfeFoldDb");
    pNormalise = apvts.getRawParameterValue ("normalise");
    pBass      = apvts.getRawParameterValue ("bassMode");
    pXover     = apvts.getRawParameterValue ("xoverHz");
    pCeiling   = apvts.getRawParameterValue ("lfeCeilingDb");
    pLowpass   = apvts.getRawParameterValue ("lfeLowpass");
    pPolarity  = apvts.getRawParameterValue ("lfePolarity");
    pMute      = apvts.getRawParameterValue ("lfeMute");
    { static const char* ids[8] = { "polL", "polR", "polC", nullptr, "polLs", "polRs", "polLsr", "polRsr" };
      for (int c = 0; c < 8; ++c) pPol[c] = ids[c] ? apvts.getRawParameterValue (ids[c]) : nullptr; }
    pTrim      = apvts.getRawParameterValue ("outputTrimDb");
    pBypass    = apvts.getRawParameterValue ("bypass");
}

bool DownmixCheckAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // 7.1 (JUCE 7.1 or 8 discrete channels), 5.1 or quad, the same on input and output.
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    return in == out && (in.size() == numCh || in.size() == 6 || in.size() == 4);
}

dmx::Params DownmixCheckAudioProcessor::buildParams() const
{
    dmx::Params p;
    if (pBypass->load() > 0.5f)
    {
        // Bypass: the engine keeps running (same latency, filters and analysis stay live), but plays the
        // plain 7.1 with the guard neutral: no bass management, no low-pass, polarity or mute, no trim,
        // ceiling at 0 dBFS. The coefficient settings stay as they are so the analysis is unchanged.
        p.listenMode = dmx::listen71;
        p.coefSet = (int) pCoef->load();
        p.customCentreDb = pCustomC->load(); p.customSideDb = pCustomS->load(); p.customRearDb = pCustomR->load();
        p.foldLfe = pFoldLfe->load() > 0.5f ? 1 : 0;
        p.lfeFoldDb = pLfeFold->load();
        p.normalise = 0;
        p.bassMode = dmx::bassOff;
        p.xoverHz = pXover->load();
        p.lfeCeilingDb = 0.0f;
        p.lfeLowpass = 0; p.lfePolarity = 0; p.lfeMute = 0;
        p.outputTrimDb = 0.0f;
        p.polMask = 0;   // bypass plays the input as it is
        return p;
    }
    p.listenMode = (int) pListen->load();
    p.coefSet = (int) pCoef->load();
    p.customCentreDb = pCustomC->load(); p.customSideDb = pCustomS->load(); p.customRearDb = pCustomR->load();
    p.foldLfe = pFoldLfe->load() > 0.5f ? 1 : 0;
    p.lfeFoldDb = pLfeFold->load();
    p.normalise = pNormalise->load() > 0.5f ? 1 : 0;
    p.bassMode = (int) pBass->load();
    p.xoverHz = pXover->load();
    p.lfeCeilingDb = pCeiling->load();
    p.lfeLowpass = pLowpass->load() > 0.5f ? 1 : 0;
    p.lfePolarity = pPolarity->load() > 0.5f ? 1 : 0;
    p.lfeMute = pMute->load() > 0.5f ? 1 : 0;
    p.outputTrimDb = pTrim->load();
    for (int c = 0; c < 8; ++c) if (pPol[c] != nullptr && pPol[c]->load() > 0.5f) p.polMask |= 1 << c;
    return p;
}

void DownmixCheckAudioProcessor::prepareToPlay (double sampleRate, int maxBlock)
{
    // a 5.1 track: the engine still has eight channels, so the two it lacks read silence and write here
    pad.assign ((size_t) juce::jmax (64, maxBlock), 0.0f);
    padOut.assign (pad.size(), 0.0f);
    engine.prepare (sampleRate);
    engine.setParams (buildParams());
    setLatencySamples (engine.getLatencySamples());
}

void DownmixCheckAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    sk::guard::clean (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), buffer.getNumSamples());
    if (resetPending.exchange (false)) engine.clearAudio();
    processInner (buffer, midi);
    if (sk::guard::bad (buffer.getArrayOfReadPointers(), buffer.getNumChannels(), buffer.getNumSamples())) { engine.reset(); buffer.clear(); }   // never stay silent
}

void DownmixCheckAudioProcessor::processInner (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 4)
    {
        buffer.clear();
        return;
    }

    engine.setParams (buildParams());   // also while bypassed: process() is never skipped

    // Channel mapping. JUCE's 7.1 set (AudioChannelSet::create7point1) is ordered
    //   0 L, 1 R, 2 C, 3 LFE, 4 Lss (left side surround), 5 Rss, 6 Lrs (left rear surround), 7 Rrs
    // and the engine is ordered L R C LFE Ls Rs Lsr Rsr (side pair first, then rear pair),
    // so each JUCE channel maps to the engine channel of the same index. Written out so a
    // different host order is a one-line change here.
    static constexpr int juceToEngine[numCh] = { dmx::chL, dmx::chR, dmx::chC, dmx::chLFE,
                                                 dmx::chLs, dmx::chRs, dmx::chLsr, dmx::chRsr };
    if (buffer.getNumChannels() >= numCh)
    {
        const float* in[numCh];
        float* out[numCh];
        for (int c = 0; c < numCh; ++c)
        {
            float* w = buffer.getWritePointer (c);
            in[juceToEngine[c]] = w;
            out[juceToEngine[c]] = w;   // in place: the engine allows aliasing
        }

        engine.process (in, out, n);
        return;
    }

    // quad (1.7.0): L R Ls Rs, the way a quad track is ordered, are engine channels L R Ls Rs; the centre, the LFE and the rears read silence
    // (before this a quad track was read as L R C LFE, so its back pair played as a centre and a bass channel)
    if (buffer.getNumChannels() < 6)
    {
        const int chunk = (int) pad.size();
        for (int off = 0; off < n; off += chunk)
        {
            const int len = juce::jmin (chunk, n - off);
            const float* in[numCh];
            float* out[numCh];
            for (int c = 0; c < numCh; ++c) { in[c] = pad.data(); out[c] = padOut.data(); }
            static constexpr int quadToEngine[4] = { dmx::chL, dmx::chR, dmx::chLs, dmx::chRs };
            for (int c = 0; c < 4; ++c)
            {
                float* w = buffer.getWritePointer (c) + off;
                in[quadToEngine[c]] = w;
                out[quadToEngine[c]] = w;
            }
            engine.process (in, out, len);
        }
        return;
    }

    // 5.1: L R C LFE Ls Rs are engine channels 0 to 5 (JUCE's 5.1 order is the same), the rears are empty
    const int chunk = (int) pad.size();
    for (int off = 0; off < n; off += chunk)
    {
        const int len = juce::jmin (chunk, n - off);
        const float* in[numCh];
        float* out[numCh];
        for (int c = 0; c < 6; ++c)
        {
            float* w = buffer.getWritePointer (c) + off;
            in[c] = w;
            out[c] = w;
        }
        in[dmx::chLsr] = in[dmx::chRsr] = pad.data();
        out[dmx::chLsr] = padOut.data();
        out[dmx::chRsr] = padOut.data() + 0;   // never read back; both rears land in the scratch
        engine.process (in, out, len);
    }
}

void DownmixCheckAudioProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, numPresets))
        return;
    for (int i = 0; i < nPresetIds; ++i)
        if (auto* p = apvts.getParameter (presetIds[i]))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (presetValues[index][i]));
            p->endChangeGesture();
        }
    currentPreset.store (index);
    apvts.state.setProperty ("preset", index, nullptr);
    editorState.userPreset.clear();
}

bool DownmixCheckAudioProcessor::presetIsEdited() const
{
    const int idx = currentPreset.load();
    for (int i = 0; i < nPresetIds; ++i)
        if (auto* v = apvts.getRawParameterValue (presetIds[i]))
            if (std::abs (v->load() - presetValues[idx][i]) > 0.15f)
                return true;
    return false;
}

juce::AudioProcessorEditor* DownmixCheckAudioProcessor::createEditor()
{
    return new sk::extra::ScaledWindow (*this, std::make_unique<DownmixCheckAudioProcessorEditor> (*this),
                                        DownmixCheckAudioProcessorEditor::designW, DownmixCheckAudioProcessorEditor::designH, editorState.uiScale);
}

void DownmixCheckAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    sk::sa::saveState (apvts, editorState, currentPreset.load(), destData);
}

void DownmixCheckAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const int p = sk::sa::loadState (apvts, editorState, data, sizeInBytes, numPresets);
    if (p >= 0)
        currentPreset.store (p);
}

SK_STANDALONE_ENTRY (DownmixCheckAudioProcessor)
