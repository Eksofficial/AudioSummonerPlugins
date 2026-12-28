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

    constexpr const char* presetExt = ".aspreset";
}

juce::AudioProcessorValueTreeState::ParameterLayout WarbandAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (int i = 0; i < wb::kNumAllParams; ++i)
    {
        const auto& p = wb::paramInfo (i);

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
    for (int i = 0; i < wb::kNumAllParams; ++i)
        raw[(size_t) i] = apvts.getRawParameterValue (wb::paramInfo (i).id);

    bypassParam = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter ("bypass"));
    link = std::make_unique<sk::link::LinkSide> (*this, apvts, "Warband", linkParams(), wb::kNumAllParams, nullptr, 0);
    licensed.store (sk::lic::isLicensed (sk::lic::warband));

    for (auto& e : inEnv)  e.store (0.0f);
    for (auto& e : outEnv) e.store (0.0f);
    refreshUserPresets();
    gestures = std::make_unique<Gestures> (*this);
    recruitTimer.fn = [this] { pollRecruits(); };
    recruitTimer.startTimerHz (10);
}

WarbandAudioProcessor::~WarbandAudioProcessor()
{
    dipTimer.stopTimer(); recruitTimer.stopTimer();
    loader.removeAllJobs (true, 20000);
    sk::closeEditorFirst (*this);
    gestures.reset();
}

void WarbandAudioProcessor::Gestures::audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index)
{
    if (juce::isPositiveAndBelow (index, wb::kNumAllParams)) proc.touched[(size_t) index].store (true);   // the layout adds them in this order
}

float WarbandAudioProcessor::getShown (int index) const
{
    if (index >= wb::kNumParams || getParam (wb::pCharge) <= 0.0f) return getParam (index);
    float v[wb::kNumParams];
    for (int i = 0; i < wb::kNumParams; ++i) v[i] = getParam (i);
    wb::applyCharge (v, getParam (wb::pCharge) / 100.0f);
    return v[index];
}

bool WarbandAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    const auto& in  = layouts.getMainInputChannelSet();
    const bool outOk = out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::create5point1()
                    || out == juce::AudioChannelSet::create7point1();
    const bool inOk = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo()
                   || in == juce::AudioChannelSet::create5point1() || in == juce::AudioChannelSet::create7point1();
    // quad (L R Ls Rs), 5.0 and an LFE-only track: input = output, placed by channel type (never read as L R C LFE)
    juce::AudioChannelSet lfeOnly; lfeOnly.addChannel (juce::AudioChannelSet::LFE);
    const bool extra = in == out && (in == juce::AudioChannelSet::quadraphonic() || in == juce::AudioChannelSet::create5point0() || in == lfeOnly);
    return extra || (outOk && inOk);
}

const juce::String WarbandAudioProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, wb::kNumPresets) ? juce::String (wb::kPresets[index].name) : juce::String();
}

void WarbandAudioProcessor::prepareToPlay (double sampleRate, int)
{
    {
        const juce::ScopedLock sl (bankLock);                         // the timer may be taking an enlisted take
        dsp.prepare (sampleRate);
        dsp.regenerate (currentSeed);
        // the recruits' rings follow the engine's input ring (its size depends on the rate)
        pendingBank.store (nullptr);
        rebuildBank();
        if (auto* b = pendingBank.exchange (nullptr)) { dsp.setRecruits (b); bankGenInUse.store (b->gen); }
    }
    nag.prepare (sampleRate);

    wasPlaying = false;

    latency = dsp.getLatencySamples();
    setLatencySamples (latency);

    dryDelay.assign ((size_t) (sk::MaxOut * (latency + 1)), 0.0f);
    dryPos = 0;
    updateLayout();

    wetSmooth.reset (sampleRate, 0.02);
    wetSmooth.setCurrentAndTargetValue (bypassParam != nullptr && bypassParam->get() ? 0.0f : 1.0f);

    dipDownK = 1.0f - (float) std::exp (-1.0 / (0.003 * sampleRate));
    dipUpK = 1.0f - (float) std::exp (-1.0 / (0.012 * sampleRate));
    dipG = presetDip.load() ? 0.0f : 1.0f;
    corrK = std::exp (-1.0 / (0.4 * sampleRate));
    cLL = cRR = cLR = 0.0;
    hop = juce::jmax (1, (int) (sampleRate / 100.0));
    hopPos = 0;
}

// Maps the host's channel layout onto the engine's channel order and decides
// how a surround input is folded down for the engine.
void WarbandAudioProcessor::updateLayout()
{
    const auto outSet = getChannelLayoutOfBus (false, 0);
    const auto inSet  = getChannelLayoutOfBus (true, 0);
    layoutOutCh = outSet.size();
    layoutInCh  = getTotalNumInputChannels();
    for (auto& k : outInternal) k = -1;
    using CS = juce::AudioChannelSet;
    layoutSurround = outSet.size() >= 4 && outSet.size() <= 5;
    layoutFoldC = layoutSurround && outSet.getChannelIndexForType (CS::centre) < 0;
    layoutMonoSum = outSet.size() == 1;
    const CS::ChannelType types[sk::MaxOut] = { CS::left, CS::right, CS::centre, CS::LFE,
                                               outSet.size() >= 8 ? CS::leftSurroundSide : CS::leftSurround,
                                               outSet.size() >= 8 ? CS::rightSurroundSide : CS::rightSurround,
                                               CS::leftSurroundRear, CS::rightSurroundRear };
    if (outSet.size() <= 2) { outInternal[0] = 0; outInternal[1] = 1; }
    else
        for (int k = 0; k < sk::MaxOut; ++k)
            if (const int idx = outSet.getChannelIndexForType (types[k]); idx >= 0 && idx < sk::MaxOut) outInternal[idx] = k;

    for (int c = 0; c < sk::MaxOut; ++c) inFoldL[c] = inFoldR[c] = 0.0;
    if (inSet.size() <= 2) { inFoldL[0] = 1.0; inFoldR[1] = 1.0; }
    else
    {
        auto fold = [&] (CS::ChannelType t, double l, double r)
        {
            if (const int idx = inSet.getChannelIndexForType (t); idx >= 0 && idx < sk::MaxOut) { inFoldL[idx] = l; inFoldR[idx] = r; }
        };
        fold (CS::left, 0.7, 0.0); fold (CS::right, 0.0, 0.7); fold (CS::centre, 0.5, 0.5);
        fold (CS::leftSurround, 0.5, 0.0); fold (CS::rightSurround, 0.0, 0.5);
        fold (CS::leftSurroundSide, 0.5, 0.0); fold (CS::rightSurroundSide, 0.0, 0.5);
        fold (CS::leftSurroundRear, 0.4, 0.0); fold (CS::rightSurroundRear, 0.0, 0.4);
    }
}

// The parameter table Puppeteer sees: every control, ranges and skew as the host has them
const sk::ParamInfo* WarbandAudioProcessor::linkParams()
{
    static sk::ParamInfo t[wb::kNumAllParams];
    static bool done = false;
    if (! done)
    {
        for (int i = 0; i < wb::kNumAllParams; ++i)
        {
            const auto& p = wb::paramInfo (i);
            if (p.kind == 1) t[i] = sk::toggle (p.id, p.name, p.def > 0.5f);
            else if (p.kind == 2) t[i] = sk::choice (p.id, p.name, wb::kShapeNames, (int) p.def);
            else
            {
                const float c = skewCentreFor (p.id);
                t[i] = sk::cont (p.id, p.name, p.lo, p.hi, p.step >= 1.0f ? 1.0f : 0.01f, p.def, p.decimals, p.unit, c > p.lo && c < p.hi ? c : 0.0f);
            }
        }
        done = true;
    }
    return t;
}

void WarbandAudioProcessor::reroll()
{
    pendingSeed.store ((unsigned int) juce::Random::getSystemRandom().nextInt (0x7fffffff) | 1u);
}

// Back to the state prepare() made, in place (no copy, no second engine, no allocation).
void WarbandAudioProcessor::restartEngine()
{
    dsp.reset();
    dsp.regenerate (currentSeed);
}

void WarbandAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    const int inCh = getTotalNumInputChannels();
    if (n < 1 || buffer.getNumChannels() < 1)
        return;

    if (const auto s = pendingSeed.exchange (0u); s != 0u)
    {
        currentSeed = s;
        dsp.regenerate (s);
    }
    if (auto* b = pendingBank.exchange (nullptr))
    {
        dsp.setRecruits (b);
        bankGenInUse.store (b->gen);
    }

    // Lock Randomness: each time playback starts, start from exactly the same state.
    const bool locked = raw[(size_t) wb::pLock]->load() > 0.5f;
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
            playing = pos->getIsPlaying();
    if (locked && playing && ! wasPlaying) restartEngine();
    wasPlaying = playing;

    // Summoner Link: the engine gets the host's values plus Puppeteer's offsets (once a block: Army Size and
    // the other rebuild-on-change controls must not be rebuilt every 32 samples). Host values are never changed.
    float vv[wb::kNumAllParams];
    for (int i = 0; i < wb::kNumAllParams; ++i) vv[i] = raw[(size_t) i]->load();
    bool linked = false;
    if (link != nullptr)
    {
        bool lplaying = false; double bpm = 120.0, ppq = 0.0;
        if (auto* ph = getPlayHead())
            if (const auto pos = ph->getPosition())
            {
                lplaying = pos->getIsPlaying();
                if (const auto bb = pos->getBpm()) bpm = *bb;
                if (const auto qq = pos->getPpqPosition()) ppq = *qq;
            }
        linked = link->target.beginBlock (getSampleRate(), lplaying, bpm, ppq);
        if (linked)
        {
            float vm[wb::kNumAllParams];
            link->target.modulate (vv, vm, 0, buffer.getNumSamples());
            for (int i = 0; i < wb::kNumAllParams; ++i) vv[i] = vm[i];
        }
    }

    if (getTotalNumOutputChannels() != layoutOutCh || inCh != layoutInCh) updateLayout();
    const int outCh = juce::jmin (layoutOutCh, buffer.getNumChannels(), sk::MaxOut);
    sk::OutMode mode = sk::OutMode::stereo;
    if (outCh >= 8) mode = sk::OutMode::surround71;
    else if (outCh >= 6 || layoutSurround) mode = sk::OutMode::surround51;   // quad and 5.0 render as 5.1
    else if (vv[wb::pHeadphones] > 0.5f) mode = sk::OutMode::binaural;
    outputMode.store ((int) mode);
    dsp.setOutput (mode, vv[wb::pLfe] / 100.0, vv[wb::pWrap] / 100.0);
    {
        const float pre[3]  = { vv[wb::pPreLow],  vv[wb::pPreMid],  vv[wb::pPreHigh] };
        const float post[3] = { vv[wb::pPostLow], vv[wb::pPostMid], vv[wb::pPostHigh] };
        dsp.setTone (pre, post, vv[wb::pTame] / 100.0, vv[wb::pScatter]);
    }

    dsp.setBabble (vv[wb::pBabble] > 0.5f, vv[wb::pBabbleAmt]);
    {
        float lay[wb::kNumLayers * 5];
        for (int l = 0; l < wb::kNumLayers; ++l)
            for (int k = 0; k < 5; ++k)
                lay[l * 5 + k] = vv[wb::layerParam (l, k)];
        dsp.setLayers (lay);
        dsp.setClean (vv[wb::pClean] > 0.5f, vv[wb::pCleanEcho] > 0.5f);
        dsp.setDuck (vv[wb::pDuck] / 100.0, vv[wb::pDuckRel]);
    }

    dsp.setRecruitMix (vv[wb::pRecruits] / 100.0, vv[wb::pRecruitLoop] > 0.5f);
    dsp.setRally (vv[wb::pRally] / 100.0);
    dsp.setVelvet (vv[wb::pVelvet] > 0.5f);

    float v[wb::kNumParams];
    for (int i = 0; i < wb::kNumParams; ++i)
        v[i] = vv[i];
    wb::applyCharge (v, vv[wb::pCharge] / 100.0f);
    dsp.setParams (v);
    liveVoicesNow.store (dsp.liveVoices(), std::memory_order_relaxed);

    wetSmooth.setTargetValue (bypassParam != nullptr && bypassParam->get() ? 0.0f : 1.0f);

    float* ch[sk::MaxOut] = {};
    for (int c = 0; c < juce::jmin (buffer.getNumChannels(), sk::MaxOut); ++c) ch[c] = buffer.getWritePointer (c);
    const int dn = latency + 1;
    const int inUse = juce::jmin (inCh, sk::MaxOut);
    float gMin = 1.0f, pkBlock = 0.0f;
    const bool isLicensedNow = licensed.load (std::memory_order_relaxed);
    const float inPkBlk = buffer.getMagnitude (0, n);   // for the link's In Level (before the block is overwritten)

    blockCount.fetch_add (1, std::memory_order_relaxed);
    const juce::SpinLock::ScopedTryLockType aud (audLock);   // hearing one recruit alone
    const float* audD = aud.isLocked() && audSound != nullptr ? audSound->data() : nullptr;
    const int audLen = audD != nullptr ? (int) audSound->size() : 0;
    const float audStep = 1.0f / (float) juce::jmax (1.0, 0.01 * getSampleRate());
    const float audCeil = juce::Decibels::decibelsToGain (vv[wb::pCeiling]);

    for (int i = 0; i < n; ++i)
    {
        float in[sk::MaxOut] = {};
        for (int c = 0; c < inUse; ++c) { const float x = ch[c][i]; in[c] = std::isfinite (x) ? x : 0.0f; }   // a NaN / Inf from upstream must not reach the feedback loops
        if (inUse == 1) in[1] = in[0];

        double inL = 0.0, inR = 0.0;
        for (int c = 0; c < juce::jmax (2, inUse); ++c) { inL += in[c] * inFoldL[c]; inR += in[c] * inFoldR[c]; }

        double out[sk::MaxOut];
        dsp.process (inL, inR, out);
        {
            double chk = 0.0;
            for (int k = 0; k < sk::MaxOut; ++k) chk += out[k];
            if (! std::isfinite (chk))   // state went bad: start clean instead of staying silent
            {
                dsp.reset(); dsp.regenerate (currentSeed);
                for (int k = 0; k < sk::MaxOut; ++k) out[k] = 0.0;
            }
        }

        if (audD != nullptr || audG > 0.0f)
        {
            const bool on = audD != nullptr && audPos < audLen;
            audG = juce::jlimit (0.0f, 1.0f, audG + (on ? audStep : -audStep));
            const double a = on ? juce::jlimit (-audCeil, audCeil, audD[audPos++]) : 0.0;
            for (int k = 0; k < sk::MaxOut; ++k) out[k] = out[k] * (1.0 - audG) + (k < 2 ? a : 0.0);
        }

        // bypass crossfade against the input on the same channel, delayed to match
        const float w = wetSmooth.getNextValue();
        { const float dt = presetDip.load (std::memory_order_relaxed) ? 0.0f : 1.0f; dipG += (dt - dipG) * (dt < dipG ? dipDownK : dipUpK); }
        const float ng = nag.next (isLicensedNow);
        float pkIn = 0.0f, pkOut = 0.0f;
        for (int c = 0; c < outCh; ++c)
        {
            const float d = c < juce::jmax (2, inUse) ? in[c] : 0.0f;
            dryDelay[(size_t) (sk::MaxOut * dryPos + c)] = d;
            const float dd = dryDelay[(size_t) (sk::MaxOut * ((dryPos + 1) % dn) + c)];
            const int k = outInternal[c];
            float wet = k >= 0 ? (float) out[k] * ng * dipG : 0.0f;
            if (layoutFoldC && (c == 0 || c == 1)) wet += (float) (0.70710678 * out[2]) * ng * dipG;   // quad has no centre
            else if (layoutMonoSum && c == 0) wet = (float) (0.5 * (out[0] + out[1])) * ng * dipG;       // LFE only: one channel
            ch[c][i] = dd + (wet - dd) * w;
            pkIn = juce::jmax (pkIn, std::abs (d));
            pkOut = juce::jmax (pkOut, std::abs (ch[c][i]));
        }
        if (++dryPos >= dn) dryPos = 0;
        {
            const double l = outCh > 0 ? ch[0][i] : 0.0, r = outCh > 1 ? ch[1][i] : l;
            cLL = corrK * cLL + (1.0 - corrK) * l * l; cRR = corrK * cRR + (1.0 - corrK) * r * r; cLR = corrK * cLR + (1.0 - corrK) * l * r;
            gMin = juce::jmin (gMin, (float) dsp.limiterGain());
            pkBlock = juce::jmax (pkBlock, pkOut);
        }

        hopIn  = juce::jmax (hopIn, pkIn);
        hopOut = juce::jmax (hopOut, pkOut);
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

    if (link != nullptr)
    {
        if (linked) link->target.endBlock (n);
        const float fall = (float) n / (float) juce::jmax (1.0, getSampleRate());
        auto lvl = [] (float pk) { return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (pk, -100.0f) + 60.0f) / 60.0f); };
        linkLvlIn = juce::jmax (lvl (inPkBlk), linkLvlIn - fall);
        linkLvlOut = juce::jmax (lvl (pkBlock), linkLvlOut - fall);
        link->target.publish (linkLvlIn, linkLvlOut, nullptr);
    }

    if (audD != nullptr && audPos >= audLen) audSlot.store (-1, std::memory_order_relaxed);   // played to its end
    dsp.outLevel = 0.0;
    {
        const double e = cLL + cRR;
        meterGr.store (20.0f * std::log10 (juce::jmax (gMin, 1.0e-4f)), std::memory_order_relaxed);
        meterPeak.store (20.0f * std::log10 (juce::jmax (pkBlock, 1.0e-6f)), std::memory_order_relaxed);
        meterMono.store (e > 1.0e-12 ? (float) (10.0 * std::log10 (juce::jmax ((e + 2.0 * cLR) / (2.0 * e), 1.0e-6))) : 0.0f, std::memory_order_relaxed);
        meterCorr.store (e > 1.0e-12 ? (float) juce::jlimit (-1.0, 1.0, cLR / std::sqrt (juce::jmax (cLL * cRR, 1.0e-24))) : 1.0f, std::memory_order_relaxed);
    }

    if (const juce::SpinLock::ScopedTryLockType lock (viewLock); lock.isLocked())
    {
        dsp.fillView (view);
        viewValid = true;
    }
}

//==============================================================================
// Recruits
namespace
{
    juce::AudioFormatManager& formats()
    {
        static juce::AudioFormatManager fm;
        static bool done = false;
        if (! done) { fm.registerBasicFormats(); done = true; }
        return fm;
    }
}

namespace
{
    // The session keeps a recruit as 16-bit FLAC, at half scale (a levelled sound can peak at +6 dB).
    juce::MemoryBlock packSound (const wb::RecruitSound& r)
    {
        juce::MemoryBlock mb;
        if (r.empty()) return mb;
        juce::HeapBlock<int> d (r.data.size());
        for (size_t i = 0; i < r.data.size(); ++i) d[i] = juce::jlimit (-32767, 32767, (int) std::lround (r.data[i] * 0.5f * 32767.0f)) * 65536;
        auto stream = std::make_unique<juce::MemoryOutputStream> (mb, false);
        juce::FlacAudioFormat flac;
        std::unique_ptr<juce::AudioFormatWriter> w (flac.createWriterFor (stream.get(), 48000.0, 1, 16, {}, 3));   // the true rate is stored beside it
        if (w == nullptr) return {};
        stream.release();                                             // the writer owns it now
        const int* chans[] = { d.get(), nullptr };
        const bool ok = w->write (chans, (int) r.data.size());
        w.reset();
        if (! ok) mb.reset();
        return mb;
    }

    std::vector<float> unpackSound (const juce::MemoryBlock& mb)
    {
        std::vector<float> out;
        juce::FlacAudioFormat flac;
        std::unique_ptr<juce::AudioFormatReader> rd (flac.createReaderFor (new juce::MemoryInputStream (mb, false), true));
        if (rd == nullptr || rd->lengthInSamples < 64 || rd->lengthInSamples > (juce::int64) (wb::kRecruitMaxSeconds * 400000.0)) return out;
        const int n = (int) rd->lengthInSamples;
        juce::HeapBlock<int> d ((size_t) n);
        int* chans[] = { d.get() };
        if (! rd->read (chans, 1, 0, n, false)) return out;
        out.resize ((size_t) n);
        for (int i = 0; i < n; ++i) out[(size_t) i] = (float) (d[i] / 65536) * (2.0f / 32767.0f);
        return out;
    }
}

// On the worker: one file to a recruit (mono, trimmed, levelled, at most 48 kHz) and its stored form.
WarbandAudioProcessor::Loaded WarbandAudioProcessor::readFile (const juce::File& file)
{
    Loaded l;
    l.path = file.getFullPathName();
    const auto name = file.getFileName();
    if (! file.existsAsFile()) { l.error = name + " is not there any more"; return l; }
    std::unique_ptr<juce::AudioFormatReader> reader (formats().createReaderFor (file));
    if (reader == nullptr || reader->sampleRate <= 0.0) { l.error = name + " can't be read: use WAV, AIFF, FLAC, OGG or MP3"; return l; }
    const auto most = (juce::int64) (wb::kRecruitMaxSeconds * reader->sampleRate);
    const int len = (int) juce::jmin<juce::int64> (reader->lengthInSamples, most);
    const int nch = (int) juce::jlimit (1u, 8u, reader->numChannels);
    if (len < 64) { l.error = name + " is too short"; return l; }
    juce::AudioBuffer<float> buf (nch, len);
    if (! reader->read (buf.getArrayOfWritePointers(), nch, 0, len)) { l.error = name + " is damaged"; return l; }
    if (nch >= 6) buf.clear (3, 0, len);                              // 5.1 and 7.1: not the LFE
    l.sound = wb::prepareRecruit (buf.getArrayOfReadPointers(), nch, len, reader->sampleRate, file.getFileNameWithoutExtension().toStdString());
    if (l.sound.empty()) { l.error = name + " is silent"; return l; }
    if (l.sound.rate > 48000.0) l.sound = wb::resampleRecruit (l.sound, 48000.0);
    if (reader->lengthInSamples > most) l.remark = name + ": the first 30 s are used";
    l.packed = packSound (l.sound);
    return l;
}

void WarbandAudioProcessor::addRecruits (const juce::StringArray& files, int slot)
{
    const int batch = ++loadBatch;
    int taken = 0;
    for (const auto& f : files)
    {
        int k = taken == 0 && juce::isPositiveAndBelow (slot, wb::kMaxRecruits) && ! loadingSlot[(size_t) slot] ? slot : -1;
        for (int i = 0; k < 0 && i < wb::kMaxRecruits; ++i) if (! hasRecruit (i) && ! loadingSlot[(size_t) i]) k = i;
        if (k < 0) break;
        loadingSlot[(size_t) k] = true;
        ++taken;
        loader.addJob ([this, k, batch, epoch = loadEpoch, file = juce::File (f)]
        {
            auto l = readFile (file);
            l.slot = k; l.epoch = epoch; l.batch = batch;
            const juce::ScopedLock sl (loadedLock);
            loaded.push_back (std::move (l));
        });
    }
    if (taken == 0 && files.size() > 0) say ("The roll is full: dismiss a recruit, or drop on the one to replace");
    else if (taken < files.size()) say (juce::String (taken) + " of " + juce::String (files.size()) + " joined: the roll is full");
    else if (onRecruitsChanged) onRecruitsChanged();
}

void WarbandAudioProcessor::placeLoaded()
{
    std::vector<Loaded> done;
    { const juce::ScopedLock sl (loadedLock); done.swap (loaded); }
    bool changed = false;
    juce::String note;
    for (auto& l : done)
    {
        if (l.epoch != loadEpoch) continue;                           // asked for before another session was opened
        loadingSlot[(size_t) l.slot] = false;
        changed = true;
        if (l.error.isNotEmpty()) { note = l.error; continue; }
        if (undoneBatch != l.batch) { undoneBatch = l.batch; pushUndo ({ {}, rollNow() }); }   // one drop, one step
        if (l.remark.isNotEmpty() && note.isEmpty()) note = l.remark;
        const juce::ScopedLock sl (bankLock);
        const auto k = (size_t) l.slot;
        sounds[k] = std::move (l.sound);
        ++soundVersion[k];
        recruitPaths[k] = l.path;
        packed[k] = std::move (l.packed); packedVersion[k] = soundVersion[k];
        l.slot = -2;
    }
    bool rebuilt = false;
    for (auto& l : done) if (l.slot == -2 && ! rebuilt) { rebuildBank(); rebuilt = true; }
    if (note.isNotEmpty()) say (note);
    else if (changed && ! rebuilt && onRecruitsChanged) onRecruitsChanged();
}

void WarbandAudioProcessor::removeRecruit (int slot)
{
    if (! hasRecruit (slot)) return;
    pushUndo ({ {}, rollNow() });
    if (auditioning() == slot) auditionRecruit (slot);
    const auto name = recruitName (slot);
    {
        const juce::ScopedLock sl (bankLock);
        sounds[(size_t) slot] = wb::RecruitSound {};
        ++soundVersion[(size_t) slot];
        recruitPaths[(size_t) slot].clear();
        rebuildBank();
    }
    say (name + " dismissed. Undo brings them back");
}

std::shared_ptr<const WarbandAudioProcessor::Roll> WarbandAudioProcessor::rollNow() const
{
    auto roll = std::make_shared<Roll>();
    const juce::ScopedLock sl (bankLock);
    for (size_t k = 0; k < (size_t) wb::kMaxRecruits; ++k)
    {
        if (sounds[k].empty()) continue;
        if (shared[k] == nullptr || sharedVersion[k] != soundVersion[k]) { shared[k] = std::make_shared<const wb::RecruitSound> (sounds[k]); sharedVersion[k] = soundVersion[k]; }
        (*roll)[k] = { shared[k], recruitPaths[k] };
    }
    return roll;
}

void WarbandAudioProcessor::setRoll (const Roll& roll)
{
    if (auditioning() >= 0) auditionRecruit (auditioning());
    const juce::ScopedLock sl (bankLock);
    for (size_t k = 0; k < (size_t) wb::kMaxRecruits; ++k)
    {
        const auto& r = roll[k];
        if (r.sound != nullptr && shared[k] == r.sound && sharedVersion[k] == soundVersion[k]) continue;   // the same recruit
        if (r.sound == nullptr && sounds[k].empty()) continue;
        sounds[k] = r.sound != nullptr ? *r.sound : wb::RecruitSound {};
        ++soundVersion[k];
        recruitPaths[k] = r.path;
        shared[k] = r.sound; sharedVersion[k] = soundVersion[k];
    }
    rebuildBank();
}

void WarbandAudioProcessor::pushUndo (UndoStep step)
{
    undoStack.push_back (std::move (step));
    if (undoStack.size() > 100) undoStack.erase (undoStack.begin());
    // old rolls hold sounds in memory: the last 12 are kept
    int rolls = 0;
    for (auto it = undoStack.rbegin(); it != undoStack.rend(); ++it)
        if (it->roll != nullptr && ++rolls > 12) { undoStack.erase (undoStack.begin(), it.base()); break; }
    redoStack.clear();
}

void WarbandAudioProcessor::clickEnlist()
{
    const int e = enlistState();
    if (e == 1) dsp.cancelEnlist();
    else if (e == 2) dsp.finishEnlist (! audioRunning());
    else if (freeRecruitSlot() < 0) say ("The roll is full: dismiss a recruit first");
    else { recruitNote.clear(); dsp.armEnlist(); }
}

void WarbandAudioProcessor::placeTake (wb::RecruitSound take)
{
    int slot = -1;
    for (int k = 0; slot < 0 && k < wb::kMaxRecruits; ++k) if (! hasRecruit (k) && ! loadingSlot[(size_t) k]) slot = k;
    if (slot < 0)
    {
        heldTake = std::move (take);
        say ("The roll is full: your take waits for a free shield");
        return;
    }
    pushUndo ({ {}, rollNow() });
    const juce::ScopedLock sl (bankLock);
    sounds[(size_t) slot] = std::move (take);
    ++soundVersion[(size_t) slot];
    recruitPaths[(size_t) slot].clear();
    rebuildBank();
}

void WarbandAudioProcessor::auditionRecruit (int slot)
{
    std::shared_ptr<const std::vector<float>> next;
    if (slot != audSlot.load() && hasRecruit (slot))
    {
        const juce::ScopedLock sl (bankLock);
        const auto k = (size_t) slot;
        const double rate = dsp.sampleRate();
        next = std::make_shared<const std::vector<float>> (std::abs (sounds[k].rate - rate) < 0.5 || rate <= 1000.0 ? sounds[k].data : wb::resampleRecruit (sounds[k], rate).data);
        recruitNote.clear();
        if (! audioRunning()) say ("Press play in your host to hear them");
    }
    audSlot.store (next != nullptr ? slot : -1);
    { const juce::SpinLock::ScopedLockType sl (audLock); audSound.swap (next); audPos = 0; }
    if (onRecruitsChanged) onRecruitsChanged();
}

// A new bank: a copy of the sounds and fresh rings, handed to the engine at its next block. Old banks are freed by
// pollRecruits once the engine has taken a newer one (it only ever moves forward).
void WarbandAudioProcessor::rebuildBank()
{
    const juce::ScopedLock sl (bankLock);
    auto b = std::make_unique<wb::RecruitBank>();
    // 2.0.1: each sound converted once to the engine's rate (windowed sinc), so the engine plays it sample for sample
    const double engineRate = dsp.ringSize() > 0 ? dsp.sampleRate() : 0.0;
    for (size_t k = 0; k < (size_t) wb::kMaxRecruits; ++k)
    {
        const auto& src = sounds[k];
        b->id[k] = src.empty() ? 0u : (uint32_t) soundVersion[k];
        if (engineRate <= 0.0 || src.empty() || std::abs (src.rate - engineRate) < 0.5) { b->slot[k] = src; continue; }
        if (convertedVersion[k] != soundVersion[k] || convertedRate[k] != engineRate || converted[k].empty())
        {
            converted[k] = wb::resampleRecruit (src, engineRate);
            convertedVersion[k] = soundVersion[k]; convertedRate[k] = engineRate;
        }
        b->slot[k] = converted[k];
    }
    b->makeRings (dsp.ringSize());
    const auto g = nextGen++;
    b->gen = g;
    auto* raw = b.get();
    banks.push_back ({ std::move (b), g });
    pendingGen.store (g);
    // 2.0.1: a bank the engine never took is freed at once (it can no longer take it), so changes made while the host
    // is not running audio do not pile up 16 MB each
    if (auto* old = pendingBank.exchange (raw))
        banks.erase (std::remove_if (banks.begin(), banks.end(), [old] (const OwnedBank& o) { return o.bank.get() == old; }), banks.end());
    { int n = 0; for (auto& r : sounds) n += r.empty() ? 0 : 1; recruitN.store (n); }
    if (onRecruitsChanged) onRecruitsChanged();
}

void WarbandAudioProcessor::pollRecruits()
{
    placeLoaded();
    const auto bc = blockCount.load();
    blocksIdle = bc != lastBlockCount ? 0 : juce::jmin (100, blocksIdle + 1);
    lastBlockCount = bc;
    // Enlist's take becomes a recruit
    if (dsp.enlistState() == 3)
    {
        std::vector<float> take;
        bool got;
        { const juce::ScopedLock sl (bankLock); got = dsp.takeEnlist (take); }
        if (got && ! take.empty())
        {
            const float* ch[1] = { take.data() };
            auto r = wb::prepareRecruit (ch, 1, (int) take.size(), dsp.sampleRate(), ("Take " + juce::String (++enlistCount)).toStdString());
            if (r.empty()) say ("Nothing was heard: no take");
            else
            {
                r.enlisted = true;
                if (r.rate > 48000.0) r = wb::resampleRecruit (r, 48000.0);
                placeTake (std::move (r));
            }
        }
    }
    if (! heldTake.empty() && freeRecruitSlot() >= 0 && ! anyLoading()) { auto t = std::move (heldTake); heldTake = wb::RecruitSound {}; placeTake (std::move (t)); }
    // free the banks the engine has moved past
    const juce::ScopedLock sl (bankLock);
    const auto inUse = bankGenInUse.load();
    const auto newest = banks.empty() ? 0 : banks.back().gen;
    banks.erase (std::remove_if (banks.begin(), banks.end(), [&] (const OwnedBank& o) { return o.gen < inUse && o.gen != newest; }), banks.end());
}

void WarbandAudioProcessor::applySpace (int index)
{
    if (! juce::isPositiveAndBelow (index, wb::kNumSpaces)) return;
    const auto& sp = wb::kSpaces[index];
    const std::pair<int, float> set[] = { { wb::pReverb, sp.reverb }, { wb::pDecay, sp.decay }, { wb::pEcho, sp.echo }, { wb::pEchoTime, sp.echoTime },
                                          { wb::pEchoFb, sp.echoFb }, { wb::pForest, sp.forest }, { wb::pAir, sp.air } };
    for (const auto& kv : set)
        if (auto* p = apvts.getParameter (wb::kParams[kv.first].id))
        {
            touched[(size_t) kv.first].store (true);
            p->setValueNotifyingHost (p->convertTo0to1 (kv.second));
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

//==============================================================================
juce::String WarbandAudioProcessor::presetName (int index) const
{
    if (juce::isPositiveAndBelow (index, wb::kNumPresets)) return wb::kPresets[index].name;
    if (isUserPreset (index)) return userNames[index - wb::kNumPresets];
    return {};
}

void WarbandAudioProcessor::applyPreset (int index, bool fromWindow)
{
    if (! juce::isPositiveAndBelow (index, numPresets()))
        return;
    // the last click wins if several come within the dip
    pendingPreset = index;
    pendingFromWindow = fromWindow;
    presetDip.store (true);
    dipTimer.fn = [this]
    {
        const int i = pendingPreset;
        pendingPreset = -1;
        if (i >= 0) applyPresetNow (i);
        presetDip.store (false);
    };
    dipTimer.startTimer (15);
}

void WarbandAudioProcessor::applyPresetNow (int index)
{
    if (! juce::isPositiveAndBelow (index, numPresets()))
        return;

    const bool user = isUserPreset (index);
    const float* values = user ? userValues[(size_t) (index - wb::kNumPresets)].data() : wb::kPresets[index].v;

    for (int i = 0; i < wb::kNumParams; ++i)
    {
        if (i == wb::pCeiling)
            continue;

        if (pendingFromWindow) touched[(size_t) i].store (true);
        if (auto* p = apvts.getParameter (wb::kParams[i].id))
            p->setValueNotifyingHost (p->convertTo0to1 (values[i]));
    }

    pendingFromWindow = false;
    if (user)
    {
        // a user preset brings back its own voice personalities too
        if (const auto sd = userSeeds[(size_t) (index - wb::kNumPresets)]; sd != 0u) pendingSeed.store (sd);
        currentUserName = userNames[index - wb::kNumPresets];
    }
    else currentUserName.clear();

    currentPreset.store (index);
    apvts.state.setProperty ("preset", user ? -1 : index, nullptr);
    apvts.state.setProperty ("userPreset", currentUserName, nullptr);
}

bool WarbandAudioProcessor::presetIsEdited() const
{
    const int idx = currentPreset.load();
    if (! juce::isPositiveAndBelow (idx, numPresets()))
        return true;

    const float* values = isUserPreset (idx) ? userValues[(size_t) (idx - wb::kNumPresets)].data() : wb::kPresets[idx].v;
    for (int i = 0; i < wb::kNumParams; ++i)
    {
        if (i == wb::pCeiling)
            continue;
        const float span = wb::kParams[i].hi - wb::kParams[i].lo;
        if (std::abs (raw[(size_t) i]->load() - values[i]) > span * 0.002f)
            return true;
    }
    return false;
}

juce::File WarbandAudioProcessor::userPresetFolder() const
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("Audio Summoner").getChildFile ("Presets").getChildFile ("Warband");
}

void WarbandAudioProcessor::refreshUserPresets()
{
    juce::StringArray names;
    std::vector<std::vector<float>> values;
    std::vector<unsigned int> seeds;
    auto files = userPresetFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + presetExt);
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFileNameWithoutExtension().compareIgnoreCase (b.getFileNameWithoutExtension()) < 0; });
    for (auto& f : files)
    {
        auto xml = juce::XmlDocument::parse (f);
        if (xml == nullptr || ! xml->hasTagName ("AudioSummonerPreset") || xml->getStringAttribute ("plugin") != "Warband")
            continue;
        std::vector<float> v ((size_t) wb::kNumParams);
        for (int i = 0; i < wb::kNumParams; ++i) v[(size_t) i] = wb::kParams[i].def;
        for (auto* e : xml->getChildWithTagNameIterator ("Param"))
            for (int i = 0; i < wb::kNumParams; ++i)
                if (e->getStringAttribute ("id") == wb::kParams[i].id)
                    v[(size_t) i] = juce::jlimit (wb::kParams[i].lo, wb::kParams[i].hi, (float) e->getDoubleAttribute ("value"));
        names.add (xml->getStringAttribute ("name", f.getFileNameWithoutExtension()));
        values.push_back (std::move (v));
        seeds.push_back ((unsigned int) xml->getStringAttribute ("seed", "0").getLargeIntValue());
    }
    userNames = names;
    userValues = std::move (values);
    userSeeds = std::move (seeds);

    if (currentUserName.isNotEmpty())
    {
        const int u = userNames.indexOf (currentUserName);
        currentPreset.store (u >= 0 ? wb::kNumPresets + u : -1);
    }
}

bool WarbandAudioProcessor::saveUserPreset (const juce::String& name)
{
    const auto clean = name.trim();
    const auto fileName = juce::File::createLegalFileName (clean);
    if (clean.isEmpty() || fileName.isEmpty()) return false;
    auto folder = userPresetFolder();
    if (! folder.createDirectory()) return false;

    juce::XmlElement xml ("AudioSummonerPreset");
    xml.setAttribute ("plugin", "Warband");
    xml.setAttribute ("name", clean);
    xml.setAttribute ("version", 1);
    xml.setAttribute ("seed", juce::String ((juce::int64) currentSeed));
    for (int i = 0; i < wb::kNumParams; ++i)
    {
        auto* e = xml.createNewChildElement ("Param");
        e->setAttribute ("id", wb::kParams[i].id);
        e->setAttribute ("value", (double) raw[(size_t) i]->load());
    }
    if (! xml.writeTo (folder.getChildFile (fileName + presetExt))) return false;

    currentUserName = clean;
    refreshUserPresets();
    apvts.state.setProperty ("preset", -1, nullptr);
    apvts.state.setProperty ("userPreset", currentUserName, nullptr);
    return true;
}

bool WarbandAudioProcessor::deleteUserPreset (int index)
{
    if (! isUserPreset (index)) return false;
    const auto name = userNames[index - wb::kNumPresets];
    bool ok = false;
    for (auto& f : userPresetFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + presetExt))
        if (auto xml = juce::XmlDocument::parse (f); xml != nullptr && xml->getStringAttribute ("name", f.getFileNameWithoutExtension()) == name)
            ok = f.deleteFile() || ok;
    if (name == currentUserName) { currentUserName.clear(); currentPreset.store (-1); apvts.state.setProperty ("userPreset", "", nullptr); }
    refreshUserPresets();
    return ok;
}

//==============================================================================
juce::AudioProcessorEditor* WarbandAudioProcessor::createEditor()
{
    return new WarbandScaledEditor (*this);
}

void WarbandAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // files still being read are part of what is saved
    if (anyLoading() && juce::MessageManager::existsAndIsCurrentThread())
    {
        for (int i = 0; i < 500 && loader.getNumJobs() > 0; ++i) juce::Thread::sleep (10);
        placeLoaded();
    }
    apvts.state.setProperty ("preset", isUserPreset (currentPreset.load()) ? -1 : currentPreset.load(), nullptr);
    apvts.state.setProperty ("userPreset", currentUserName, nullptr);
    apvts.state.setProperty ("seed", (int) currentSeed, nullptr);
    auto state = apvts.copyState();
    state.setProperty ("uiScale", uiScale, nullptr);
    // the recruits travel with the session: 16-bit mono FLAC (2.3.0; plain samples before), with their names and where they came from
    juce::ValueTree rec ("RECRUITS");
    const juce::ScopedLock sl (bankLock);
    rec.setProperty ("takes", enlistCount, nullptr);
    for (int k = 0; k < wb::kMaxRecruits; ++k)
    {
        const auto& r = sounds[(size_t) k];
        if (r.empty()) continue;
        if (packedVersion[(size_t) k] != soundVersion[(size_t) k] || packed[(size_t) k].isEmpty())
        {
            packed[(size_t) k] = packSound (r);
            packedVersion[(size_t) k] = soundVersion[(size_t) k];
        }
        juce::ValueTree t ("R");
        t.setProperty ("slot", k, nullptr);
        t.setProperty ("name", juce::String (r.name), nullptr);
        t.setProperty ("rate", r.rate, nullptr);
        t.setProperty ("enlisted", r.enlisted, nullptr);
        t.setProperty ("path", recruitPaths[(size_t) k], nullptr);
        t.setProperty ("flac", juce::var (packed[(size_t) k]), nullptr);
        rec.appendChild (t, nullptr);
    }
    state.appendChild (rec, nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void WarbandAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));

    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        uiScale = juce::jlimit (0.7f, 2.5f, (float) (double) tree.getProperty ("uiScale", 1.15));
        tree.removeProperty ("uiScale", nullptr);
        {
            // 2.0 recruits (a 1.x session has none)
            const juce::ScopedLock sl (bankLock);
            ++loadEpoch;                                              // files still being read belonged to the old session
            loadingSlot.fill (false);
            heldTake = wb::RecruitSound {};
            // 2.3.0: a sound the plugin already holds is not decoded and converted again (hosts restore a state at every undo)
            auto before = std::move (sounds);
            for (auto& r : sounds) r = wb::RecruitSound {};
            const auto versionWas = soundVersion;
            for (auto& v : soundVersion) ++v;
            for (auto& p : recruitPaths) p.clear();
            const auto rec = tree.getChildWithName ("RECRUITS");
            if (rec.isValid())
            {
                enlistCount = (int) rec.getProperty ("takes", 0);
                for (const auto& t : rec)
                {
                    const int k = (int) t.getProperty ("slot", -1);
                    if (! juce::isPositiveAndBelow (k, wb::kMaxRecruits)) continue;
                    auto& r = sounds[(size_t) k];
                    if (const auto* fl = t.getProperty ("flac").getBinaryData())
                    {
                        const auto z = (size_t) k;
                        if (packedVersion[z] == versionWas[z] && ! before[z].empty() && packed[z] == *fl)
                        {
                            r = std::move (before[z]);
                            soundVersion[z] = versionWas[z];
                        }
                        else
                        {
                            r.data = unpackSound (*fl);
                            packed[z] = *fl; packedVersion[z] = soundVersion[z];
                        }
                    }
                    else if (const auto* mb = t.getProperty ("pcm").getBinaryData())   // 2.0 to 2.2
                    {
                        const auto* d = static_cast<const juce::int16*> (mb->getData());
                        r.data.resize (mb->getSize() / sizeof (juce::int16));
                        for (size_t i = 0; i < r.data.size(); ++i) r.data[i] = d[i] * (2.0f / 32767.0f);
                    }
                    if (r.empty()) continue;
                    r.name = t.getProperty ("name", "Recruit").toString().toStdString();
                    r.rate = juce::jlimit (8000.0, 384000.0, (double) t.getProperty ("rate", 48000.0));
                    r.enlisted = (bool) t.getProperty ("enlisted", false);
                    recruitPaths[(size_t) k] = t.getProperty ("path", "").toString();
                }
                tree.removeChild (rec, nullptr);
            }
            rebuildBank();
        }
        apvts.replaceState (tree);
        undoStack.clear(); redoStack.clear(); undoSnap.clear();
        currentPreset.store ((int) apvts.state.getProperty ("preset", 0));
        currentUserName = apvts.state.getProperty ("userPreset", "").toString();
        if (currentUserName.isNotEmpty()) refreshUserPresets();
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
