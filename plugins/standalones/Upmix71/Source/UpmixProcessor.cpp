#include "UpmixProcessor.h"
#include "SummonerKit/SkGuard.h"
#include "UpmixEditor.h"
#include "UpmixPresets.h"
#include <cmath>
#include <algorithm>

const char* Upmix71AudioProcessor::presetNames[Upmix71AudioProcessor::numPresets] =
    { "Passthrough (stereo)", "Gentle 7.1", "Wide Immersive", "Dialogue Center", "Mono Source Spread",
      "Film Score", "Music Wide", "Concert Hall Feel", "Game Ambience", "Podcast Center",
      "Trailer Impact", "Subtle Room", "Front Heavy", "Mono Ambience Bed", "Bass Rumble",
      "Rain", "Forest Wind", "Crowd", "Cave Bed",
      "Film Score (Canopy)", "Dialogue Scene", "Action Trailer", "Game Ambience (Canopy)", "Game Music", "Cave (Canopy)",
      "Open Air", "Subtle Safe", "Concert Hall", "Horror Bed", "Narration", "Wide Front, Calm" };

namespace
{
    const char* presetIds[9] = { "center", "side", "rear", "lfe", "width", "front", "ceiling", "master", "mono" };
    const char* bedIds[8] = { "bedSideLevel", "bedSideWidth", "bedRearLevel", "bedRearWidth", "bedDrift", "bedDriftRate", "bedDark", "bedSeed" };
    // the preset tables (UpmixPresets.h) are in the old linear percentages (what the sound is); the dials are on the dB law now, so a level dial gets the position that sounds the same
    float dialPos (const char* id, float linearPct) { return upl::isLevelId (id) ? upl::legacyPercent (linearPct) : linearPct; }
}

void Upmix71AudioProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, numPresets))
        return;
    // every preset sets all three modes (UpmixPresets.h) and leaves the mode alone
    const auto f = upp::make (index);
    auto set = [this] (const char* id, float v)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (dialPos (id, v)));
    };
    for (int i = 0; i < 9; ++i) set (presetIds[i], f.up[i]);
    for (int i = 0; i < 8; ++i) set (bedIds[i], f.bed[i]);
    for (int i = 0; i < cny::kNumParams; ++i)
        if (i != cny::pLevel && i != cny::pSource)
            set (cnyId (i).toRawUTF8(), f.cny[i]);
    currentPreset.store (index);
    apvts.state.setProperty ("preset", index, nullptr);
    editorState.userPreset.clear();
}

juce::String Upmix71AudioProcessor::paramHelp (const juce::String& id) const
{
    if (id.startsWith ("cny_"))
        for (int i = 0; i < cny::kNumParams; ++i)
            if (i != cny::pLevel && i != cny::pSource && cnyId (i) == id) return cny::help (i);
    if (id == "center")  return "How much of what both speakers share (voices, bass, the middle) moves to the centre speaker. Also used in Ambience Bed mode.";
    if (id == "front")   return "Level of the front left and right speakers. Also used in Ambience Bed mode.";
    if (id == "inCenter")   return "A 5.1 input's own centre channel: 0 removes it, 100 % leaves it as it is, more lifts it. (Upmix mode)";
    if (id == "inSurround") return "A 5.1 or quad input's own surround channels: 0 removes them, 100 % leaves them as they are, more lifts them. Side and Rear add ambience on top. (Upmix mode)";
    if (id == "inLfe")      return "A 5.1 input's own LFE channel: 0 removes it, 100 % leaves it as it is, more lifts it. The LFE dial adds bass made from the mix on top. (Upmix mode)";
    if (id == "side")    return "Ambience sent to the side surrounds (delayed, decorrelated, never the dry centre).";
    if (id == "rear")    return "Ambience sent to the rear surrounds, a little later than the sides.";
    if (id == "width")   return "How much of the stereo difference feeds the surrounds: more is wider and more enveloping.";
    if (id == "lfe")     return "Low end (below 100 Hz) sent to the LFE / sub channel. Also used in Ambience Bed mode.";
    if (id == "ceiling") return "Maximum output level on every channel (linked look-ahead limiter).";
    if (id == "master")  return "Overall output level.";
    if (id == "mono")    return "For mono sources: uses the left input only and spreads it into a full surround field.";
    if (id == "mode")    return "Upmix: spreads a stereo mix into 7.1 (the original behaviour). Ambience Bed: builds a seven-channel bed of drifting, decorrelated ambience from the input (rain, wind, crowd, room tone), with no delay-based upmix. Canopy: the Canopy plugin's upmixer, which judges four frequency bands apart (voices to the centre, room behind you, hits kept in front) and adds a Room.";
    if (id == "bedSideLevel") return "Ambience Bed: level of the side surrounds (Ls and Rs).";
    if (id == "bedSideWidth") return "Ambience Bed: side surrounds, from a mono copy (0%) to fully decorrelated left and right (100%).";
    if (id == "bedRearLevel") return "Ambience Bed: level of the rear surrounds (Lb and Rb).";
    if (id == "bedRearWidth") return "Ambience Bed: rear surrounds, from a mono copy (0%) to fully decorrelated left and right (100%).";
    if (id == "bedDrift")     return "Ambience Bed: how much the surround rings slowly wander, so the bed never sits still.";
    if (id == "bedDriftRate") return "Ambience Bed: how fast the drift moves, in Hz. Slow is calm, faster is restless.";
    if (id == "bedDark")      return "Ambience Bed: how much darker the surrounds get, the rears more than the sides, for a sense of depth.";
    if (id == "bedSeed")      return "Ambience Bed: picks the random layout of the surrounds. The same number always sounds the same; try others for a different room.";
    if (id == "source")  return "What is on the input. Auto reads the bus: stereo is the usual upmix, a 4-channel input is quad (L R Ls Rs) and a 6-channel input is 5.1. On an 8-channel track choose Quad (channels 3 and 4 are the rears) or 5.1 yourself. Quad and 5.1 keep what they have: their surrounds go to the side speakers as they are, and Rear Surround builds the back pair from them (so 5.1 becomes 7.1). Side Surround adds extra ambience on top. Quad still gets its centre from Center, 5.1 keeps its own centre and LFE (LFE adds bass from the front pair). Upmix mode only.";
    if (id == "preview") return "Hear the surround result on headphones: all the speakers are rendered binaurally to outputs 1 and 2. For checking only, turn it off to render.";
    return {};
}

bool Upmix71AudioProcessor::presetIsEdited() const
{
    // only what the mode you are in shows: Upmix the nine Upmix values, Ambience Bed those and the bed's, Canopy Ceiling, Master, Mono and its own
    const auto f = upp::make (currentPreset.load());
    const int mode = modeIndex();
    auto far = [this] (const char* id, float v, float tol)
    {
        if (auto* r = apvts.getRawParameterValue (id)) return std::abs (r->load() - dialPos (id, v)) > tol;
        return false;
    };
    for (int i = 0; i < 9; ++i)
        if (mode != 2 || i >= 6)
            if (far (presetIds[i], f.up[i], 0.3f)) return true;
    if (mode == 1)
        for (int i = 0; i < 8; ++i)
            if (far (bedIds[i], f.bed[i], i == 5 ? 0.005f : 0.3f)) return true;
    if (mode == 2)
        for (int i = 0; i < cny::kNumParams; ++i)
            if (i != cny::pLevel && i != cny::pSource)
                if (far (cnyId (i).toRawUTF8(), f.cny[i], cny::kParams[i].step < 0.1f ? 0.02f : 0.3f)) return true;
    return false;
}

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

    addFloat ("center",  "Center",         0.0f, 100.0f, 1.0f,   0.0f, "%");
    addFloat ("side",    "Side Surround",  0.0f, 200.0f, 1.0f,   0.0f, "%");
    addFloat ("rear",    "Rear Surround",  0.0f, 200.0f, 1.0f,   0.0f, "%");
    addFloat ("lfe",     "LFE",            0.0f, 100.0f, 1.0f,   0.0f, "%");
    addFloat ("width",   "Surround Width", 0.0f, 200.0f, 1.0f, 100.0f, "%");
    addFloat ("front",   "Front L/R",      0.0f, 200.0f, 1.0f, 100.0f, "%");
    // Upmix mode, a 5.1 or quad input: the level of the input's own centre, surrounds and LFE (100 % = as it is; the dB law)
    addFloat ("inCenter",   "Input Centre",    0.0f, 200.0f, 1.0f, 100.0f, "%");
    addFloat ("inSurround", "Input Surrounds", 0.0f, 200.0f, 1.0f, 100.0f, "%");
    addFloat ("inLfe",      "Input LFE",       0.0f, 200.0f, 1.0f, 100.0f, "%");
    addFloat ("ceiling", "Ceiling",      -12.0f,   0.0f, 0.1f,   0.0f, "dB");
    addFloat ("master",  "Master",       -24.0f,  12.0f, 0.1f,   0.0f, "dB");

    addBool ("mono",       "Mono Source", false);
    addBool ("preview",    "Headphone Preview", false);

    for (int i = 0; i < numOut; ++i)
        addBool ("solo" + juce::String (i), juce::String ("Solo ") + channelNames[i], false);

    // Ambience Bed mode (appended: existing sessions load as before, in Upmix mode)
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "mode", 1 }, "Mode", juce::StringArray { "Upmix", "Ambience Bed", "Canopy" }, 0));
    addFloat ("bedSideLevel", "Bed Side Level",  0.0f, 200.0f, 1.0f,  upl::legacyPercent (80.0f), "%");   // (the dial law: 80 % of gain is this dial position)
    addFloat ("bedSideWidth", "Bed Side Width",  0.0f, 100.0f, 1.0f, 100.0f, "%");
    addFloat ("bedRearLevel", "Bed Rear Level",  0.0f, 200.0f, 1.0f,  upl::legacyPercent (70.0f), "%");
    addFloat ("bedRearWidth", "Bed Rear Width",  0.0f, 100.0f, 1.0f, 100.0f, "%");
    addFloat ("bedDrift",     "Bed Drift",       0.0f, 100.0f, 1.0f,  30.0f, "%");
    addFloat ("bedDriftRate", "Bed Drift Rate",  0.02f, 0.3f, 0.01f,  0.08f, "Hz");
    addFloat ("bedDark",      "Bed Dark",        0.0f, 100.0f, 1.0f,  50.0f, "%");
    addFloat ("bedSeed",      "Bed Seed",        1.0f, 999.0f, 1.0f,   1.0f, "");

    // what is on the input (appended: old sessions load as before, Auto on a stereo input is the old behaviour)
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "source", 1 }, "Source", juce::StringArray { "Auto", "Stereo", "Quad", "5.1" }, 0));

    // Canopy mode (appended: the Canopy plugin's own dials; Master and Ceiling are shared, Source and Mono Source pick what is on the input)
    for (int i = 0; i < cny::kNumParams; ++i)
    {
        if (i == cny::pLevel || i == cny::pSource) continue;
        const auto& k = cny::kParams[i];
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { cnyId (i).toRawUTF8(), 1 }, juce::String ("Canopy ") + k.name,
            juce::NormalisableRange<float> (k.lo, k.hi, k.step), upl::isLevelId (cnyId (i).toRawUTF8()) ? upl::legacyPercent (k.def) : k.def,
            juce::AudioParameterFloatAttributes().withLabel (k.unit)));
    }

    return layout;
}

// Your own presets (MY PRESETS) saved before the dB dial law hold linear percentages: once, carry each level dial in them to the position that
// sounds the same (the originals are kept in a before-dial-law folder next to them), then leave a marker so new presets are never converted.
static void convertUserPresetsOnce (const sk::extra::UserPresets& up)
{
    const auto dir = up.folder();
    const auto marker = dir.getChildFile (".dial-law-2");
    if (marker.existsAsFile()) return;
    const auto backup = dir.getChildFile ("before-dial-law");
    for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.aspreset"))
        if (auto xml = juce::XmlDocument::parse (f))
        {
            bool changed = false;
            for (auto* e : xml->getChildWithTagNameIterator ("param"))
                if (upl::isLevelId (e->getStringAttribute ("id").toRawUTF8()))
                {
                    if (! changed) { backup.createDirectory(); f.copyFileTo (backup.getChildFile (f.getFileName())); }
                    e->setAttribute ("value", (double) upl::legacyPercent ((float) e->getDoubleAttribute ("value")));
                    changed = true;
                }
            if (changed) xml->writeTo (f);
        }
    dir.createDirectory();
    marker.create();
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
    pInCenter   = apvts.getRawParameterValue ("inCenter");
    pInSurround = apvts.getRawParameterValue ("inSurround");
    pInLfe      = apvts.getRawParameterValue ("inLfe");
    pWidth   = apvts.getRawParameterValue ("width");
    pFront   = apvts.getRawParameterValue ("front");
    pCeiling = apvts.getRawParameterValue ("ceiling");
    pMaster  = apvts.getRawParameterValue ("master");
    pMono    = apvts.getRawParameterValue ("mono");
    pPreview = apvts.getRawParameterValue ("preview");
    licensed.store (sk::lic::isLicensed (sk::lic::upmix));
    convertUserPresetsOnce (userPresets);

    for (int i = 0; i < numOut; ++i)
        pSolo[(size_t) i] = apvts.getRawParameterValue ("solo" + juce::String (i));

    pMode         = apvts.getRawParameterValue ("mode");
    pBedSideLevel = apvts.getRawParameterValue ("bedSideLevel");
    pBedSideWidth = apvts.getRawParameterValue ("bedSideWidth");
    pBedRearLevel = apvts.getRawParameterValue ("bedRearLevel");
    pBedRearWidth = apvts.getRawParameterValue ("bedRearWidth");
    pBedDrift     = apvts.getRawParameterValue ("bedDrift");
    pBedDriftRate = apvts.getRawParameterValue ("bedDriftRate");
    pBedDark      = apvts.getRawParameterValue ("bedDark");
    pBedSeed      = apvts.getRawParameterValue ("bedSeed");
    pSource       = apvts.getRawParameterValue ("source");
    for (int i = 0; i < cny::kNumParams; ++i)
        if (i != cny::pLevel && i != cny::pSource) pCny[i] = apvts.getRawParameterValue (cnyId (i));

    for (auto& m : meters)
        m.store (0.0f);
}

bool Upmix71AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // 7.1 (8 outputs), 5.1 (6 outputs: sides and rears share the surrounds), quad (4: the centre and LFE fold into the fronts), or
    // stereo (2 outputs: always the headphone preview). The input can be anything
    // from mono up to 8 channels (only the first two are used).
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    const int o = out.size();
    return (o == numOut || o == 6 || o == 4 || o == 2) && in.size() >= 1 && in.size() <= numOut;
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
    nag.prepare (fs);
    {
        // headphone preview: each speaker where it stands, 2 m away (order L R C LFE Lb Rb Ls Rs)
        const double az[numOut] = { -30.0, 30.0, 0.0, 0.0, -150.0, 150.0, -90.0, 90.0 };
        for (int i = 0; i < numOut; ++i) { binObj[(size_t) i].prepare (fs); binObj[(size_t) i].set (az[i] * juce::MathConstants<double>::pi / 180.0, 0.0, 2.0); }
    }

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
    dirBufL.assign ((size_t) delaySize, 0.0f);
    dirBufR.assign ((size_t) delaySize, 0.0f);
    wp = 0;

    // Each surround gets its own pair of short allpasses, so the copies are decorrelated
    const double apMs[4][2] = { { 3.1, 7.3 }, { 4.3, 8.9 }, { 5.3, 11.1 }, { 6.7, 12.7 } };
    for (int k = 0; k < 4; ++k)
        for (int j = 0; j < 2; ++j)
        {
            auto& a = deco[(size_t) k][(size_t) j];
            a.buf.assign ((size_t) std::max (8, (int) (apMs[k][j] * 0.001 * fs)), 0.0f);
            a.pos = 0;
            a.g = 0.55f;
        }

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
    lim.prepare (fs, lookaheadMs, limiterReleaseMs);
    laSamples = lim.latency();

    setLatencySamples (laSamples);

    // Smoothers
    auto init = [this] (juce::SmoothedValue<float>& s, float v, double seconds)
    {
        s.reset (fs, seconds);
        s.setCurrentAndTargetValue (v);
    };

    auto dial = [] (float pct) { return (float) upl::gain ((double) pct * 0.01, true); };   // (2.8.5: as in the block, so the first 20 ms are not too loud)
    init (smCenter, dial (pCenter->load()), 0.02);
    init (smSide,   dial (pSide->load()), 0.02);
    init (smRear,   dial (pRear->load()), 0.02);
    init (smLfe,    dial (pLfe->load()), 0.02);
    init (smInC, (float) upl::gain ((double) pInCenter->load()   * 0.01, true), 0.02);
    init (smInS, (float) upl::gain ((double) pInSurround->load() * 0.01, true), 0.02);
    init (smInL, (float) upl::gain ((double) pInLfe->load()      * 0.01, true), 0.02);
    init (smWidth,  pWidth->load()  * 0.01f, 0.02);
    init (smFront,  dial (pFront->load()), 0.02);
    init (smMaster, juce::Decibels::decibelsToGain (pMaster->load()), 0.02);

    bedEngine.prepare (fs);
    bedPos = bedLen = 0;
    activeBed = isBedMode();
    activeCanopy = isCanopyMode();
    cnyEngine.prepare (fs);
    cnyEngine.regenerate (1u);
    cnyEngine.setLayoutMask (0xFF);
    cnyEngine.reset();
    init (smModeGain, 1.0f, 0.01);
    activeView = -1;
    dryRing.assign ((size_t) (numOut * laSamples), 0.0f);
    dryPart.assign ((size_t) (numOut * partLen), 0.0f);
    dryPos = 0; bypassSet = false;

    float targets[numOut];
    computeMuteTargets (targets);
    for (int i = 0; i < numOut; ++i)
        init (smMute[(size_t) i], targets[i], 0.004);

    for (auto& m : meters)
        m.store (0.0f);
    grHold.store (1.0f);
}

void Upmix71AudioProcessor::runBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool bypassed)
{
    if (resetPending.exchange (false)) needsReset = true;
    sk::asWavOrder (*this, buffer, [&] (juce::AudioBuffer<float>& w)
    {
        float* c[numOut];
        const int nc = juce::jmin ((int) numOut, w.getNumChannels()), n = w.getNumSamples();
        for (int s = 0; s < n; s += partLen)
        {
            for (int i = 0; i < nc; ++i) c[i] = w.getWritePointer (i) + s;
            juce::AudioBuffer<float> part (c, nc, juce::jmin (partLen, n - s));
            processPart (part, midi, bypassed);
        }
    });
}

void Upmix71AudioProcessor::processPart (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool bypassed)
{
    sk::guard::clean (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), buffer.getNumSamples());
    if (needsReset) { needsReset = false; prepareToPlay (fs, 0); }   // a bad output last block: start clean (allocates, once, only then)
    const int n = buffer.getNumSamples(), nc = juce::jmin ((int) numOut, buffer.getNumChannels()), nIn = getTotalNumInputChannels();
    if (! dryRing.empty())
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < nc; ++c)
            {
                float& r = dryRing[(size_t) (dryPos * numOut + c)];
                dryPart[(size_t) (c * partLen + i)] = r;
                r = c < nIn ? buffer.getSample (c, i) : 0.0f;
            }
            if (++dryPos >= laSamples) dryPos = 0;
        }
    if (! bypassSet) { bypassSet = true; bypassG = bypassed ? 1.0f : 0.0f; }
    processInner (buffer, midi);
    if (bypassed || bypassG > 0.0f)
    {
        const float st = 1.0f / (float) juce::jmax (1.0, 0.015 * fs);
        for (int i = 0; i < n; ++i)
        {
            bypassG = juce::jlimit (0.0f, 1.0f, bypassG + (bypassed ? st : -st));
            for (int c = 0; c < nc; ++c)
            {
                const float w = buffer.getSample (c, i), d = dryPart[(size_t) (c * partLen + i)];
                buffer.setSample (c, i, bypassG >= 1.0f ? d : w + (d - w) * bypassG);
            }
        }
    }
    if (sk::guard::bad (buffer.getArrayOfReadPointers(), buffer.getNumChannels(), buffer.getNumSamples())) { needsReset = true; buffer.clear(); }
}

void Upmix71AudioProcessor::processInner (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numIn      = getTotalNumInputChannels();

    const int outCh = getTotalNumOutputChannels();
    outChannels.store (outCh);
    if (buffer.getNumChannels() < juce::jmax (2, outCh) || sideBuf.empty() || dirBufL.empty())
    {
        buffer.clear();
        return;
    }
    const bool lic = licensed.load (std::memory_order_relaxed);
    float blockPeak[numOut] = {};

    // Block-rate parameter reads
    auto dial = [] (float pct) { return (float) upl::gain ((double) pct * 0.01, true); };   // the level dials follow the dB law (UpmixLaw.h)
    smCenter.setTargetValue (dial (pCenter->load()));
    smSide.setTargetValue   (dial (pSide->load()));
    smRear.setTargetValue   (dial (pRear->load()));
    smLfe.setTargetValue    (dial (pLfe->load()));
    smInC.setTargetValue    (dial (pInCenter->load()));
    smInS.setTargetValue    (dial (pInSurround->load()));
    smInL.setTargetValue    (dial (pInLfe->load()));
    smWidth.setTargetValue  (pWidth->load()  * 0.01f);
    smFront.setTargetValue  (dial (pFront->load()));
    smMaster.setTargetValue (juce::Decibels::decibelsToGain (pMaster->load()));

    float targets[numOut];
    computeMuteTargets (targets);
    for (int i = 0; i < numOut; ++i)
        smMute[(size_t) i].setTargetValue (targets[i]);

    // what is on the input: 0 stereo (the original), 1 quad (L R Ls Rs), 2 5.1 (L R C LFE Ls Rs)
    int src = 0;
    switch ((int) (pSource->load() + 0.5f))
    {
        case 0: src = numIn == 4 ? 1 : (numIn == 6 ? 2 : 0); break;
        case 2: src = numIn >= 4 ? 1 : 0; break;
        case 3: src = numIn >= 6 ? 2 : 0; break;
        default: break;
    }
    // the source, Mono Source and the preview change in the same dip as the mode (they clicked)
    const int view = src | ((src == 0 && (pMono->load() > 0.5f || numIn < 2)) ? 4 : 0) | ((outCh == 2 || pPreview->load() > 0.5f) ? 8 : 0);
    if (activeView < 0) activeView = view;

    // Mode switch: fade out, change at the block edge once silent, fade back in
    if (modeIndex() != (activeBed ? 1 : (activeCanopy ? 2 : 0)) || view != activeView)
    {
        if (smModeGain.getTargetValue() > 0.0f)
            smModeGain.setTargetValue (0.0f);
        else if (! smModeGain.isSmoothing())
        {
            activeView = view;
            const bool newMode = modeIndex() != (activeBed ? 1 : (activeCanopy ? 2 : 0));
            activeBed = isBedMode();
            activeCanopy = isCanopyMode();
            bedPos = bedLen = 0;
            if (! newMode) {}
            else if (activeBed) bedEngine.reset();
            else if (activeCanopy) cnyEngine.reset();
            else { std::fill (sideBuf.begin(), sideBuf.end(), 0.0f); std::fill (dirBufL.begin(), dirBufL.end(), 0.0f); std::fill (dirBufR.begin(), dirBufR.end(), 0.0f); }
            smModeGain.setTargetValue (1.0f);
        }
    }
    else if (smModeGain.getTargetValue() < 1.0f)
        smModeGain.setTargetValue (1.0f);

    const bool bedNow = activeBed, canopyNow = activeCanopy;
    src = activeView & 3;
    const bool mono = (activeView & 4) != 0, preview = (activeView & 8) != 0;
    if (canopyNow)
    {
        // Canopy's engine takes its own dials; Source and Mono Source say what is on the input (a 5.1 input counts as quad: its surrounds are the rears)
        float cv[cny::kNumParams];
        for (int i = 0; i < cny::kNumParams; ++i) cv[i] = pCny[i] != nullptr ? pCny[i]->load() : cny::kParams[i].def;
        for (int i : { (int) cny::pCentre, (int) cny::pFront, (int) cny::pSurround, (int) cny::pRoom, (int) cny::pBass })
            cv[i] = (float) (100.0 * upl::gain ((double) cv[i] * 0.01, true));   // the level dials follow the dB law; the engine takes the gain as a percentage
        cv[cny::pLevel] = 0.0f;
        cv[cny::pSource] = (float) (src != 0 ? cny::sQuad : (mono ? cny::sMono : cny::sStereo));
        cnyEngine.setLayoutMask (0xFF);
        cnyEngine.setParams (cv);
    }
    if (bedNow)
    {
        bed::Params bp;
        bp.front     = dial (pFront->load());
        bp.centre    = dial (pCenter->load());
        bp.sideLevel = dial (pBedSideLevel->load());
        bp.sideWidth = pBedSideWidth->load() * 0.01f;
        bp.rearLevel = dial (pBedRearLevel->load());
        bp.rearWidth = pBedRearWidth->load() * 0.01f;
        bp.drift     = pBedDrift->load() * 0.01f;
        bp.driftRate = pBedDriftRate->load();
        bp.depthDark = pBedDark->load() * 0.01f;
        bp.lfe       = dial (pLfe->load());
        bp.seed      = pBedSeed->load();
        bp.master    = 0.0f;   // the processor's own master smoother follows the limiter
        bedEngine.setParams (bp);
        bedPos = bedLen = 0;
    }

    const double ceilingLin = std::pow (10.0, (double) pCeiling->load() / 20.0);

    float* ch[numOut] = {};
    for (int i = 0; i < juce::jmin (numOut, buffer.getNumChannels()); ++i)
        ch[i] = buffer.getWritePointer (i);

    const int delayMask = delaySize - 1;

    float blockMinGain = 1.0f;

    for (int n = 0; n < numSamples; ++n)
    {
        // Read both inputs before any output is written to the same buffer
        const double inL = (double) ch[0][n];
        const double inR = mono || ch[1] == nullptr ? inL : (double) ch[1][n];
        // a quad or 5.1 input: its own surrounds, centre and LFE (read before anything is written at n)
        const double srcRearL = src == 1 ? (double) ch[2][n] : (src == 2 ? (double) ch[4][n] : 0.0);
        const double srcRearR = src == 1 ? (double) ch[3][n] : (src == 2 ? (double) ch[5][n] : 0.0);
        const double srcC     = src == 2 ? (double) ch[2][n] : 0.0;
        const double srcLfe   = src == 2 ? (double) ch[3][n] : 0.0;
        const bool ext = src != 0;

        const double centerAmt = (double) smCenter.getNextValue();
        const double sideAmt   = (double) smSide.getNextValue();
        const double rearAmt   = (double) smRear.getNextValue();
        const double lfeAmt    = (double) smLfe.getNextValue();
        const double widthAmt  = (double) smWidth.getNextValue();
        const double frontAmt  = (double) smFront.getNextValue();
        const double inCAmt    = (double) smInC.getNextValue();
        const double inSAmt    = (double) smInS.getNextValue();
        const double inLAmt    = (double) smInL.getNextValue();
        const double masterLin = (double) smMaster.getNextValue();

        double out[numOut];
        double extL = 0.0, extR = 0.0;   // the input's own surrounds inside out[6] / out[7] (2.4.0: a fold to 5.1 or quad keeps them at full level)

        if (canopyNow)
        {
            // Engine order L R C LFE Ls Rs Lsr Rsr -> output order L R C LFE Lb Rb Ls Rs (as the bed)
            double cin[8] = { inL, inR, ext ? srcRearL : 0.0, ext ? srcRearR : 0.0, 0.0, 0.0, 0.0, 0.0 }, ce[8];
            cnyEngine.processMulti (cin, 8, ce);
            out[0] = ce[0]; out[1] = ce[1]; out[2] = ce[2]; out[3] = ce[3];
            out[4] = ce[6]; out[5] = ce[7]; out[6] = ce[4]; out[7] = ce[5];
            if (src == 2) { out[2] += srcC * inCAmt; out[3] += srcLfe * inLAmt; }   // 2.4.0: a 5.1 input keeps its own centre and LFE (they were dropped)
        }
        else if (bedNow)
        {
            // Engine order L R C LFE Ls Rs Lsr Rsr -> output order L R C LFE Lb Rb Ls Rs
            if (bedPos >= bedLen)
            {
                bedLen = juce::jmin (bedChunk, numSamples - n);
                bedPos = 0;
                float* o8[8] = { bedOut[0], bedOut[1], bedOut[2], bedOut[3], bedOut[4], bedOut[5], bedOut[6], bedOut[7] };
                // inputs ahead of n have not been overwritten yet (outputs are written at n and earlier only)
                bedEngine.process (ch[0] + n, (mono || ch[1] == nullptr) ? nullptr : ch[1] + n, o8, bedLen);
            }
            out[0] = bedOut[0][bedPos]; out[1] = bedOut[1][bedPos]; out[2] = bedOut[2][bedPos]; out[3] = bedOut[3][bedPos];
            out[4] = bedOut[6][bedPos]; out[5] = bedOut[7][bedPos];   // rears -> Lb Rb
            out[6] = bedOut[4][bedPos]; out[7] = bedOut[5][bedPos];   // sides -> Ls Rs
            ++bedPos;
        }
        else
        {
            const double mid  = 0.5 * (inL + inR);
            const double side = 0.7071 * (inL - inR) * widthAmt;

            // Correlation tracker: ~1 = centered/mono-like, ~0 = wide
            runLL = corrCoeff * runLL + (1.0 - corrCoeff) * inL * inL;
            runRR = corrCoeff * runRR + (1.0 - corrCoeff) * inR * inR;
            runLR = corrCoeff * runLR + (1.0 - corrCoeff) * inL * inR;

            const double denom = std::sqrt (std::max (runLL * runRR, 0.0)) + 1.0e-9;
            const double corr  = juce::jlimit (0.0, 1.0, runLR / denom);

            const double cGain = src == 2 ? 0.0 : centerAmt * corr;   // a 5.1 input has its own centre
            const double outC  = src == 2 ? srcC * inCAmt : cGain * mid;   // (Input Centre: the 5.1 input's own centre)
            const double outL  = inL * (1.0 - 0.5 * cGain) * frontAmt;
            const double outR  = inR * (1.0 - 0.5 * cGain) * frontAmt;

            const double sGain = ext ? 1.0 : 1.0 - 0.5 * corr;

            // Four delayed taps of the side (ambience) signal, plus a decorrelated
            // copy of the matching front channel. The direct copy grows as the
            // material gets more mono, so the surrounds still get signal even
            // when there is no stereo / surround information at all.
            // a quad or 5.1 input: the taps are fed from its own surrounds (and a little of the front's ambience)
            sideBuf[(size_t) wp] = (float) (ext ? 0.35 * side : side);
            dirBufL[(size_t) wp] = (float) (ext ? srcRearL * inSAmt : inL);
            dirBufR[(size_t) wp] = (float) (ext ? srcRearR * inSAmt : inR);
            const double direct = ext ? 0.9 : 0.35 + 0.45 * corr;
            auto dirTap = [&] (const std::vector<float>& b, int d, int k)
            {
                float x = b[(size_t) ((wp - d) & delayMask)];
                x = deco[(size_t) k][0].process (x);
                x = deco[(size_t) k][1].process (x);
                return (double) x * direct;
            };
            const double lsRaw =  (double) sideBuf[(size_t) ((wp - dLs) & delayMask)] + dirTap (dirBufL, dLs, 0);
            const double rsRaw = -(double) sideBuf[(size_t) ((wp - dRs) & delayMask)] + dirTap (dirBufR, dRs, 1);
            const double lbRaw =  (double) sideBuf[(size_t) ((wp - dLb) & delayMask)] + dirTap (dirBufL, dLb, 2);
            const double rbRaw = -(double) sideBuf[(size_t) ((wp - dRb) & delayMask)] + dirTap (dirBufR, dRb, 3);
            wp = (wp + 1) & delayMask;

            // Bandwidth limit, then fixed high-pass
            lsLp = surrCoeff * lsLp + (1.0 - surrCoeff) * lsRaw;
            rsLp = surrCoeff * rsLp + (1.0 - surrCoeff) * rsRaw;
            lbLp = surrCoeff * lbLp + (1.0 - surrCoeff) * lbRaw;
            rbLp = surrCoeff * rbLp + (1.0 - surrCoeff) * rbRaw;

            // a quad or 5.1 input: its surrounds play on the side speakers as they are; Side Surround adds ambience on top
            extL = ext ? srcRearL * inSAmt : 0.0; extR = ext ? srcRearR * inSAmt : 0.0;
            const double outLs = (ext ? srcRearL * inSAmt : 0.0) + sideAmt * sGain * hpLs.process (lsLp);
            const double outRs = (ext ? srcRearR * inSAmt : 0.0) + sideAmt * sGain * hpRs.process (rsLp);
            const double outLb = rearAmt * sGain * hpLb.process (lbLp);
            const double outRb = rearAmt * sGain * hpRb.process (rbLp);

            // LFE: 4th-order Linkwitz-Riley low-pass of the mid signal
            const double outLfe = srcLfe * inLAmt + lfeAmt * lfeB.process (lfeA.process (mid));

            const double o8[numOut] = { outL, outR, outC, outLfe, outLb, outRb, outLs, outRs };
            for (int i = 0; i < numOut; ++i) out[i] = o8[i];
        }

        // 2.4.0: a Master boost (above 0 dB) goes in before the limiter, so the Ceiling holds on every format; a cut stays after it (as before)
        const double preG = std::max (1.0, masterLin), postG = std::min (1.0, masterLin);
        const double modeGain = (double) smModeGain.getNextValue() * preG;
        if (modeGain != 1.0)
            for (int i = 0; i < numOut; ++i)
                out[i] *= modeGain;
        extL *= modeGain; extR *= modeGain;

        // Solo mutes (before the limiter)
        for (int i = 0; i < numOut; ++i)
        {
            const double m = (double) smMute[(size_t) i].getNextValue();
            out[i] *= m;
            if (i == 6) extL *= m; else if (i == 7) extR *= m;
        }

        // ---- the fold to the output format, then the linked look-ahead limiter (the kit's: 2 ms look-ahead, 120 ms release, an exact
        // window minimum) on the channels that are actually sent. 2.3.0: the fold used to come after the limiter and was then hard-clipped
        // at the ceiling (up to about 3 dB over on the 5.1 surrounds and 7 dB on the quad fronts on a hot input)
        double lo[numOut] = {};
        int nl = numOut;
        if (preview)
        {
            // every speaker rendered at your ears, on outputs 1 and 2
            double l = 0.0, r = 0.0;
            for (int i = 0; i < numOut; ++i)
            {
                if (i == 3) { l += out[i] * 0.7071; r += out[i] * 0.7071; continue; }   // LFE: both ears
                binObj[(size_t) i].process (out[i], 1.0, l, r);
            }
            lo[0] = l * 0.5; lo[1] = r * 0.5; nl = 2;
        }
        else if (outCh == 6)
        {
            // 5.1: L R C LFE Ls Rs, the sides and rears share the surrounds
            lo[0] = out[0]; lo[1] = out[1]; lo[2] = out[2]; lo[3] = out[3];
            lo[4] = extL + (out[6] - extL + out[4]) * 0.7071; lo[5] = extR + (out[7] - extR + out[5]) * 0.7071; nl = 6;   // (the input's own surrounds at full level)
        }
        else if (outCh == 4)
        {
            // quad: L R Ls Rs. The centre folds into the fronts (-3 dB), the LFE into both (-6 dB), the sides and rears share the surrounds
            lo[0] = out[0] + out[2] * 0.7071 + out[3] * 0.5; lo[1] = out[1] + out[2] * 0.7071 + out[3] * 0.5;
            lo[2] = extL + (out[6] - extL + out[4]) * 0.7071; lo[3] = extR + (out[7] - extR + out[5]) * 0.7071; nl = 4;
        }
        else
            for (int i = 0; i < numOut; ++i) lo[i] = out[i];
        lim.setCeiling (ceilingLin);
        lim.process (lo, nl);
        const double grNow = lim.gainReduction();
        blockMinGain = std::min (blockMinGain, (float) grNow);

        const double og = postG * (double) nag.next (lic);
        for (int i = 0; i < numOut; ++i)   // the meters: the 8 speakers, at the limiter's gain now
            blockPeak[i] = juce::jmax (blockPeak[i], (float) std::abs (out[i] * grNow * og));
        if (nl == numOut)
            for (int i = 0; i < numOut; ++i) ch[i][n] = (float) (lo[i] * og);
        else
        {
            for (int c = 0; c < nl; ++c) ch[c][n] = (float) juce::jlimit (-ceilingLin, ceilingLin, lo[c] * og);   // (a guard for Master above 0 dB, as before)
            for (int c = nl; c < outCh; ++c) ch[c][n] = 0.0f;
        }
    }

    // Meters
    const float decay = std::exp (-(float) numSamples / (0.4f * (float) fs));

    for (int i = 0; i < numOut; ++i)
    {
        const float peak = blockPeak[i];   // the 8 speakers, whatever the output format
        meters[(size_t) i].store (juce::jmax (peak, meters[(size_t) i].load() * decay));
    }

    const float held = 1.0f - (1.0f - grHold.load()) * decay;
    grHold.store (std::min (held, blockMinGain));
}

juce::AudioProcessorEditor* Upmix71AudioProcessor::createEditor()
{
    return new sk::extra::ScaledWindow (*this, std::make_unique<Upmix71AudioProcessorEditor> (*this),
                                        Upmix71AudioProcessorEditor::designW, Upmix71AudioProcessorEditor::designH, editorState.uiScale);
}

void Upmix71AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    apvts.state.setProperty ("preset", currentPreset.load(), nullptr);
    apvts.state.setProperty ("dialLaw", 1, nullptr);   // the level dials are on the dB law (2.0.0); a session without this carries linear values
    auto state = apvts.copyState();
    editorState.save (state);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void Upmix71AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));

    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        // a session saved before the dB dial law (2.0.0) holds linear percentages: carry each level dial to the position that sounds the same
        // (a 1.13.0 session whose DB DIAL LAW switch was on is already on the law)
        if (! tree.hasProperty ("dialLaw"))
        {
            const auto lawChild = tree.getChildWithProperty ("id", "law");
            if (! (lawChild.isValid() && (double) lawChild.getProperty ("value") > 0.5))
                for (int i = 0; i < tree.getNumChildren(); ++i)
                {
                    auto c = tree.getChild (i);
                    const juce::String id = c.getProperty ("id").toString();
                    if (upl::isLevelId (id.toRawUTF8()) && c.hasProperty ("value"))
                        c.setProperty ("value", (double) upl::legacyPercent ((float) (double) c.getProperty ("value")), nullptr);
                }
            tree.setProperty ("dialLaw", 1, nullptr);
        }
        editorState.load (tree);
        apvts.replaceState (tree);
        // Sessions saved before Ambience Bed existed have none of its parameters: back to Upmix and the defaults
        if (! apvts.state.getChildWithProperty ("id", "mode").isValid())
            for (auto* id : { "mode", "bedSideLevel", "bedSideWidth", "bedRearLevel", "bedRearWidth", "bedDrift", "bedDriftRate", "bedDark", "bedSeed" })
                if (auto* p = apvts.getParameter (id))
                    p->setValueNotifyingHost (p->getDefaultValue());
        currentPreset.store (juce::jlimit (0, numPresets - 1, (int) apvts.state.getProperty ("preset", 0)));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Upmix71AudioProcessor();
}
