#include "UpmixProcessor.h"
#include "UpmixEditor.h"
#include <cmath>
#include <algorithm>

// Output order (WAV / FFmpeg 7.1): L R C LFE Lb Rb Ls Rs
const char* Upmix71AudioProcessor::channelNames[Upmix71AudioProcessor::numOut] =
    { "L", "R", "C", "LFE", "Lb", "Rb", "Ls", "Rs" };

namespace
{
    // Fixed internal settings (not exposed to the user)
    constexpr double surroundHighPassHz = 120.0;
    constexpr double lfeCrossoverHz     = 100.0;
    constexpr double sideDelayMs        = 15.0;
    constexpr double rearDelayMs        = 30.0;
    constexpr double leftRightOffsetMs  = 6.0;
    constexpr double lookaheadMs        = 2.0;
    constexpr double limiterReleaseMs   = 120.0;

    // 2nd-order Butterworth (Q = 1/sqrt 2), RBJ cookbook form
    void makeButterworth (UpmixBiquad& bq, double fs, double freq, bool highpass)
    {
        const double w0 = 2.0 * juce::MathConstants<double>::pi * std::min (freq, fs * 0.45) / fs;
        const double cw = std::cos (w0);
        const double al = std::sin (w0) / 1.41421356237;
        const double a0 = 1.0 + al;

        if (highpass)
        {
            bq.b0 = (1.0 + cw) * 0.5 / a0;
            bq.b1 = -(1.0 + cw) / a0;
        }
        else
        {
            bq.b0 = (1.0 - cw) * 0.5 / a0;
            bq.b1 = (1.0 - cw) / a0;
        }

        bq.b2 = bq.b0;
        bq.a1 = -2.0 * cw / a0;
        bq.a2 = (1.0 - al) / a0;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout Upmix71AudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&layout] (const char* id, const juce::String& name,
                               float lo, float hi, float step, float def, const juce::String& unit)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name,
            juce::NormalisableRange<float> (lo, hi, step), def,
            juce::AudioParameterFloatAttributes().withLabel (unit)));
    };

    auto addBool = [&layout] (const juce::String& id, const juce::String& name, bool def)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { id, 1 }, name, def));
    };

    addFloat ("center",  "Center",         0.0f, 100.0f, 1.0f,  60.0f, "%");
    addFloat ("side",    "Side Surround",  0.0f, 200.0f, 1.0f,  45.0f, "%");
    addFloat ("rear",    "Rear Surround",  0.0f, 200.0f, 1.0f,  30.0f, "%");
    addFloat ("lfe",     "LFE",            0.0f, 100.0f, 1.0f,  40.0f, "%");
    addFloat ("width",   "Surround Width", 0.0f, 200.0f, 1.0f, 100.0f, "%");
    addFloat ("front",   "Front L/R",      0.0f, 200.0f, 1.0f, 100.0f, "%");
    addFloat ("ceiling", "Ceiling",      -12.0f,   0.0f, 0.1f,  -1.0f, "dB");
    addFloat ("master",  "Master",       -24.0f,  12.0f, 0.1f,   0.0f, "dB");

    addBool ("mono",       "Mono Source", false);

    for (int i = 0; i < numOut; ++i)
        addBool ("solo" + juce::String (i), juce::String ("Solo ") + channelNames[i], false);

    return layout;
}

Upmix71AudioProcessor::Upmix71AudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::discreteChannels (8), true)),
      apvts (*this, nullptr, "Upmix71", createParameterLayout())
{
    pCenter  = apvts.getRawParameterValue ("center");
    pSide    = apvts.getRawParameterValue ("side");
    pRear    = apvts.getRawParameterValue ("rear");
    pLfe     = apvts.getRawParameterValue ("lfe");
    pWidth   = apvts.getRawParameterValue ("width");
    pFront   = apvts.getRawParameterValue ("front");
    pCeiling = apvts.getRawParameterValue ("ceiling");
    pMaster  = apvts.getRawParameterValue ("master");
    pMono    = apvts.getRawParameterValue ("mono");

    for (int i = 0; i < numOut; ++i)
        pSolo[(size_t) i] = apvts.getRawParameterValue ("solo" + juce::String (i));

    for (auto& m : meters)
        m.store (0.0f);
}

bool Upmix71AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // 8 outputs; the input can be anything from mono up to 8 channels
    // (only the first two input channels are used).
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    return out.size() == numOut && in.size() >= 1 && in.size() <= numOut;
}

bool Upmix71AudioProcessor::anySoloActive() const
{
    for (auto* p : pSolo)
        if (p->load() > 0.5f)
            return true;
    return false;
}

bool Upmix71AudioProcessor::isSoloed (int ch) const
{
    return pSolo[(size_t) ch]->load() > 0.5f;
}

void Upmix71AudioProcessor::computeMuteTargets (float* t) const
{
    const bool any = anySoloActive();

    for (int i = 0; i < numOut; ++i)
        t[i] = any ? (isSoloed (i) ? 1.0f : 0.0f) : 1.0f;
}

void Upmix71AudioProcessor::setSolo (int ch, bool on)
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

void Upmix71AudioProcessor::soloPress (int ch, bool add)
{
    if (ch < 0 || ch >= numOut)
        return;

    if (add)
    {
        setSolo (ch, ! isSoloed (ch));
        return;
    }

    int count = 0;
    for (int i = 0; i < numOut; ++i)
        if (isSoloed (i))
            ++count;

    const bool wasOnly = isSoloed (ch) && count == 1;

    for (int i = 0; i < numOut; ++i)
        setSolo (i, ! wasOnly && i == ch);
}

void Upmix71AudioProcessor::clearSolos()
{
    for (int i = 0; i < numOut; ++i)
        setSolo (i, false);
}

void Upmix71AudioProcessor::prepareToPlay (double sampleRate, int)
{
    fs = sampleRate > 0.0 ? sampleRate : 44100.0;

    corrCoeff = std::exp (-1.0 / (0.050 * fs));
    surrCoeff = std::exp (-2.0 * juce::MathConstants<double>::pi * 12000.0 / fs);
    relCoeff  = std::exp (-1.0 / (limiterReleaseMs * 0.001 * fs));

    runLL = runRR = runLR = 0.0;

    // Surround delays (right channels sit a few ms later than left)
    const int maxDelay = delaySize - 1;
    dLs = std::min ((int) std::floor (sideDelayMs * 0.001 * fs), maxDelay);
    dRs = std::min ((int) std::floor ((sideDelayMs + leftRightOffsetMs) * 0.001 * fs), maxDelay);
    dLb = std::min ((int) std::floor (rearDelayMs * 0.001 * fs), maxDelay);
    dRb = std::min ((int) std::floor ((rearDelayMs + leftRightOffsetMs) * 0.001 * fs), maxDelay);

    sideBuf.assign ((size_t) delaySize, 0.0f);
    wp = 0;

    lsLp = rsLp = lbLp = rbLp = 0.0;

    for (auto* bq : { &hpLs, &hpRs, &hpLb, &hpRb })
    {
        makeButterworth (*bq, fs, surroundHighPassHz, true);
        bq->reset();
    }

    for (auto* bq : { &lfeA, &lfeB })
    {
        makeButterworth (*bq, fs, lfeCrossoverHz, false);
        bq->reset();
    }

    // Limiter
    laSamples = std::max (1, std::min ((int) std::floor (lookaheadMs * 0.001 * fs), laSize - 2));
    winLen    = laSamples + 1;
    laPos     = 0;
    limGain   = 1.0;

    for (auto& v : aud)
        v.assign ((size_t) laSize, 0.0f);

    gBuf.assign ((size_t) laSize, 1.0);
    mBuf.assign ((size_t) laSize, 1.0);
    mSum = (double) winLen;

    setLatencySamples (laSamples);

    // Smoothers
    auto init = [this] (juce::SmoothedValue<float>& s, float v, double seconds)
    {
        s.reset (fs, seconds);
        s.setCurrentAndTargetValue (v);
    };

    init (smCenter, pCenter->load() * 0.01f, 0.02);
    init (smSide,   pSide->load()   * 0.01f, 0.02);
    init (smRear,   pRear->load()   * 0.01f, 0.02);
    init (smLfe,    pLfe->load()    * 0.01f, 0.02);
    init (smWidth,  pWidth->load()  * 0.01f, 0.02);
    init (smFront,  pFront->load()  * 0.01f, 0.02);
    init (smMaster, juce::Decibels::decibelsToGain (pMaster->load()), 0.02);

    float targets[numOut];
    computeMuteTargets (targets);
    for (int i = 0; i < numOut; ++i)
        init (smMute[(size_t) i], targets[i], 0.004);

    for (auto& m : meters)
        m.store (0.0f);
    grHold.store (1.0f);
}

void Upmix71AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numIn      = getTotalNumInputChannels();

    if (buffer.getNumChannels() < numOut || sideBuf.empty())
    {
        buffer.clear();
        return;
    }

    // Block-rate parameter reads
    smCenter.setTargetValue (pCenter->load() * 0.01f);
    smSide.setTargetValue   (pSide->load()   * 0.01f);
    smRear.setTargetValue   (pRear->load()   * 0.01f);
    smLfe.setTargetValue    (pLfe->load()    * 0.01f);
    smWidth.setTargetValue  (pWidth->load()  * 0.01f);
    smFront.setTargetValue  (pFront->load()  * 0.01f);
    smMaster.setTargetValue (juce::Decibels::decibelsToGain (pMaster->load()));

    float targets[numOut];
    computeMuteTargets (targets);
    for (int i = 0; i < numOut; ++i)
        smMute[(size_t) i].setTargetValue (targets[i]);

    const bool mono = pMono->load() > 0.5f || numIn < 2;
    const double ceilingLin = std::pow (10.0, (double) pCeiling->load() / 20.0);

    float* ch[numOut];
    for (int i = 0; i < numOut; ++i)
        ch[i] = buffer.getWritePointer (i);

    const int delayMask = delaySize - 1;
    const int laMask    = laSize - 1;

    float blockMinGain = 1.0f;

    for (int n = 0; n < numSamples; ++n)
    {
        // Read both inputs before any output is written to the same buffer
        const double inL = (double) ch[0][n];
        const double inR = mono ? inL : (double) ch[1][n];

        const double centerAmt = (double) smCenter.getNextValue();
        const double sideAmt   = (double) smSide.getNextValue();
        const double rearAmt   = (double) smRear.getNextValue();
        const double lfeAmt    = (double) smLfe.getNextValue();
        const double widthAmt  = (double) smWidth.getNextValue();
        const double frontAmt  = (double) smFront.getNextValue();
        const double masterLin = (double) smMaster.getNextValue();

        const double mid  = 0.5 * (inL + inR);
        const double side = 0.7071 * (inL - inR) * widthAmt;

        // Correlation tracker: ~1 = centered/mono-like, ~0 = wide
        runLL = corrCoeff * runLL + (1.0 - corrCoeff) * inL * inL;
        runRR = corrCoeff * runRR + (1.0 - corrCoeff) * inR * inR;
        runLR = corrCoeff * runLR + (1.0 - corrCoeff) * inL * inR;

        const double denom = std::sqrt (std::max (runLL * runRR, 0.0)) + 1.0e-9;
        const double corr  = juce::jlimit (0.0, 1.0, runLR / denom);

        const double cGain = centerAmt * corr;
        const double outC  = cGain * mid;
        const double outL  = inL * (1.0 - 0.5 * cGain) * frontAmt;
        const double outR  = inR * (1.0 - 0.5 * cGain) * frontAmt;

        const double sGain = 1.0 - 0.5 * corr;

        // Four delayed taps of the side signal
        sideBuf[(size_t) wp] = (float) side;
        const double lsRaw =  (double) sideBuf[(size_t) ((wp - dLs) & delayMask)];
        const double rsRaw = -(double) sideBuf[(size_t) ((wp - dRs) & delayMask)];
        const double lbRaw =  (double) sideBuf[(size_t) ((wp - dLb) & delayMask)];
        const double rbRaw = -(double) sideBuf[(size_t) ((wp - dRb) & delayMask)];
        wp = (wp + 1) & delayMask;

        // Bandwidth limit, then fixed high-pass
        lsLp = surrCoeff * lsLp + (1.0 - surrCoeff) * lsRaw;
        rsLp = surrCoeff * rsLp + (1.0 - surrCoeff) * rsRaw;
        lbLp = surrCoeff * lbLp + (1.0 - surrCoeff) * lbRaw;
        rbLp = surrCoeff * rbLp + (1.0 - surrCoeff) * rbRaw;

        const double outLs = sideAmt * sGain * hpLs.process (lsLp);
        const double outRs = sideAmt * sGain * hpRs.process (rsLp);
        const double outLb = rearAmt * sGain * hpLb.process (lbLp);
        const double outRb = rearAmt * sGain * hpRb.process (rbLp);

        // LFE: 4th-order Linkwitz-Riley low-pass of the mid signal
        const double outLfe = lfeAmt * lfeB.process (lfeA.process (mid));

        double out[numOut] = { outL, outR, outC, outLfe, outLb, outRb, outLs, outRs };

        // Solo mutes (before the limiter)
        for (int i = 0; i < numOut; ++i)
            out[i] *= (double) smMute[(size_t) i].getNextValue();

        // ---- Linked 8-channel lookahead limiter ----
        double peak = 0.0;
        for (int i = 0; i < numOut; ++i)
            peak = std::max (peak, std::abs (out[i]));

        const double g = (peak > ceilingLin && peak > 1.0e-9) ? ceilingLin / peak : 1.0;
        gBuf[(size_t) laPos] = g;

        // Minimum gain over the lookahead window
        double wMin = g;
        for (int k = 1; k < winLen; ++k)
            wMin = std::min (wMin, gBuf[(size_t) ((laPos - k) & laMask)]);

        // Moving average of that minimum so gain glides down before the peak
        mBuf[(size_t) laPos] = wMin;
        mSum += wMin - mBuf[(size_t) ((laPos - winLen) & laMask)];
        const double env = mSum / (double) winLen;

        // Instant follow downward, smooth release upward
        limGain = (env < limGain) ? env : relCoeff * limGain + (1.0 - relCoeff) * env;
        limGain = std::min (limGain, 1.0);
        blockMinGain = std::min (blockMinGain, (float) limGain);

        for (int i = 0; i < numOut; ++i)
            aud[(size_t) i][(size_t) laPos] = (float) out[i];

        const int rd = (laPos - laSamples) & laMask;

        for (int i = 0; i < numOut; ++i)
        {
            const double y = juce::jlimit (-ceilingLin, ceilingLin,
                                           (double) aud[(size_t) i][(size_t) rd] * limGain);
            ch[i][n] = (float) (y * masterLin);
        }

        laPos = (laPos + 1) & laMask;
    }

    // Meters
    const float decay = std::exp (-(float) numSamples / (0.4f * (float) fs));

    for (int i = 0; i < numOut; ++i)
    {
        const float peak = buffer.getMagnitude (i, 0, numSamples);
        meters[(size_t) i].store (juce::jmax (peak, meters[(size_t) i].load() * decay));
    }

    const float held = 1.0f - (1.0f - grHold.load()) * decay;
    grHold.store (std::min (held, blockMinGain));
}

juce::AudioProcessorEditor* Upmix71AudioProcessor::createEditor()
{
    return new Upmix71AudioProcessorEditor (*this);
}

void Upmix71AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void Upmix71AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));

    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Upmix71AudioProcessor();
}
