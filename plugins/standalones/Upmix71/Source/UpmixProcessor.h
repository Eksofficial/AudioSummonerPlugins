#pragma once
#include "SummonerKit/SkDsp.h"
#include "SummonerKit/SkSafeClose.h"
#include "SummonerKit/SkSpeakerOrder.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <vector>
#include "SummonerKit/SkExtras.h"
#include "SummonerKit/SkLicense.h"
#include "SummonerKit/SkSpatial.h"
#include "BedDsp.h"
#include "UpmixLaw.h"
#include "CanopyDsp.h"   // Canopy mode: the Canopy plugin's engine, shared (plain C++)

struct UpmixBiquad
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    inline double process (double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void reset() noexcept { z1 = z2 = 0.0; }
};

class Upmix71AudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numOut    = 8;
    static constexpr int delaySize = 32768;   // power of two
    static constexpr int laSize    = 2048;    // power of two
    static const char* channelNames[numOut];

    Upmix71AudioProcessor();
    ~Upmix71AudioProcessor() override { sk::closeEditorFirst (*this); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override { runBlock (b, m, false); }
    void processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override { runBlock (b, m, true); }   // the input, as late as the sound is
    void runBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&, bool bypassed);
    void processPart (juce::AudioBuffer<float>&, juce::MidiBuffer&, bool bypassed);
    void reset() override { resetPending.store (true); }   // the host stopped: the next block starts without the old sound
    std::atomic<bool> resetPending { false };
    void processInner (juce::AudioBuffer<float>&, juce::MidiBuffer&);

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Upmix71"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }   // 2.4.0: Canopy mode's Room rings for about 4 s (was 0: hosts could cut it)

    static constexpr int numPresets = 31;   // 15 Upmix, 4 Ambience Bed, 12 Canopy
    static const char* presetNames[numPresets];

    int getNumPrograms() override { return numPresets; }
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override
    {
        return juce::isPositiveAndBelow (index, numPresets) ? juce::String (presetNames[index]) : juce::String();
    }
    void applyPreset (int index);
    int  getPresetIndex() const { return currentPreset.load(); }
    bool presetIsEdited() const;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Used by the editor
    float getMeterLevel (int ch) const { return meters[(size_t) ch].load(); }
    float getGainReduction() const { return grHold.load(); }   // linear gain, 1 = none
    bool anySoloActive() const;
    bool isSoloed (int ch) const;
    void soloPress (int ch, bool add);   // click = solo only this, add = toggle in a multi-solo
    void clearSolos();

    juce::AudioProcessorValueTreeState apvts;

    // window size, Undo / Redo and user presets
    sk::extra::EditorState editorState;
    sk::extra::UserPresets userPresets { "Upmix71" };
    sk::extra::ParamSet presetParams()
    {
        juce::StringArray ids { "center", "side", "rear", "lfe", "width", "front", "ceiling", "master", "mono",
                                "bedSideLevel", "bedSideWidth", "bedRearLevel", "bedRearWidth", "bedDrift", "bedDriftRate", "bedDark", "bedSeed", "mode" };
        for (int i = 0; i < cny::kNumParams; ++i)
            if (i != cny::pLevel && i != cny::pSource) ids.add (cnyId (i));
        return { apvts, ids };
    }
    static juce::String cnyId (int i) { return juce::String ("cny_") + cny::kParams[i].id; }   // Canopy mode's parameters (not Level or Source: Master and Source are shared)
    juce::String paramHelp (const juce::String& id) const;

    // licensing (offline keys)
    std::atomic<bool> licensed { false };
    juce::String activateLicense (const juce::String& key)
    {
        const auto err = sk::lic::activate (key, sk::lic::upmix);
        if (err.isEmpty()) licensed.store (true);
        return err;
    }
    void recheckLicense() { licensed.store (sk::lic::isLicensed (sk::lic::upmix)); }
    int outputChannels() const { return outChannels.load(); }
    int sourceChoice() const { return pSource != nullptr ? (int) (pSource->load() + 0.5f) : 0; }   // 0 Auto, 1 Stereo, 2 Quad, 3 5.1
    int  modeIndex() const { return pMode != nullptr ? juce::jlimit (0, 2, (int) (pMode->load() + 0.5f)) : 0; }   // 0 Upmix, 1 Ambience Bed, 2 Canopy
    bool isBedMode() const { return modeIndex() == 1; }
    bool isCanopyMode() const { return modeIndex() == 2; }

private:
    sk::lic::Nag nag;
    std::atomic<int> outChannels { 8 };
    std::atomic<float>* pPreview = nullptr;
    std::array<sk::BinObj, numOut> binObj;   // headphone preview: the 7.1 speakers at your ears
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void computeMuteTargets (float* targets) const;
    void setSolo (int ch, bool on);

    // Parameters (raw atomic pointers)
    std::atomic<float>* pCenter  = nullptr;
    std::atomic<float>* pSide    = nullptr;
    std::atomic<float>* pRear    = nullptr;
    std::atomic<float>* pLfe     = nullptr;
    std::atomic<float>* pInCenter = nullptr, * pInSurround = nullptr, * pInLfe = nullptr;   // the input's own channels (a 5.1 or quad source), Upmix mode
    std::atomic<float>* pWidth   = nullptr;
    std::atomic<float>* pFront   = nullptr;
    std::atomic<float>* pCeiling = nullptr;
    std::atomic<float>* pMaster  = nullptr;
    std::atomic<float>* pMono    = nullptr;
    std::atomic<float>* pSource       = nullptr;   // 0 Auto, 1 Stereo, 2 Quad, 3 5.1
    std::atomic<float>* pMode         = nullptr;   // 0 = Upmix, 1 = Ambience Bed
    std::atomic<float>* pBedSideLevel = nullptr;
    std::atomic<float>* pBedSideWidth = nullptr;
    std::atomic<float>* pBedRearLevel = nullptr;
    std::atomic<float>* pBedRearWidth = nullptr;
    std::atomic<float>* pBedDrift     = nullptr;
    std::atomic<float>* pBedDriftRate = nullptr;
    std::atomic<float>* pBedDark      = nullptr;
    std::atomic<float>* pBedSeed      = nullptr;
    std::array<std::atomic<float>*, numOut> pSolo {};   // one per output channel
    std::atomic<int> currentPreset { 0 };

    // Direct (decorrelated) feed to the surrounds, so they work on mono material too
    std::vector<float> dirBufL, dirBufR;
    struct Allpass
    {
        std::vector<float> buf;
        int pos = 0;
        float g = 0.5f;

        float process (float x)
        {
            const float bo = buf[(size_t) pos];
            const float v = x - g * bo;
            buf[(size_t) pos] = v;
            if (++pos >= (int) buf.size())
                pos = 0;
            return bo + g * v;
        }
    };
    std::array<std::array<Allpass, 2>, 4> deco;   // Ls, Rs, Lb, Rb

    // Smoothers
    juce::SmoothedValue<float> smCenter, smSide, smRear, smLfe, smWidth, smFront, smMaster, smInC, smInS, smInL;
    std::array<juce::SmoothedValue<float>, numOut> smMute;

    // DSP state
    double fs = 44100.0;

    double corrCoeff = 0.0, surrCoeff = 0.0, relCoeff = 0.0;
    double runLL = 0.0, runRR = 0.0, runLR = 0.0;

    std::vector<float> sideBuf;
    int wp = 0;
    int dLs = 0, dRs = 0, dLb = 0, dRb = 0;

    double lsLp = 0.0, rsLp = 0.0, lbLp = 0.0, rbLp = 0.0;
    UpmixBiquad hpLs, hpRs, hpLb, hpRb;      // fixed surround high-pass
    UpmixBiquad lfeA, lfeB;                  // fixed LR4 low-pass for the LFE

    // Ambience Bed mode (BedDsp.h): engine order L R C LFE Ls Rs Lsr Rsr, mapped to the
    // output order L R C LFE Lb Rb Ls Rs (sides -> 6..7, rears -> 4..5) in processBlock
    static constexpr int bedChunk = 512;
    bed::Engine bedEngine;
    float bedOut[numOut][bedChunk] = {};
    int bedPos = 0, bedLen = 0;
    bool activeBed = false;                       // the mode actually running (changes at block edges, with a fade)
    bool activeCanopy = false;
    cny::Dsp cnyEngine;                           // Canopy mode: engine order L R C LFE Ls Rs Lsr Rsr, mapped like the bed
    std::atomic<float>* pCny[cny::kNumParams] = {};
    juce::SmoothedValue<float> smModeGain;        // fade out, switch, fade in

    // Limiter
    sk::Limiter lim;
    int laSamples = 1;
    bool needsReset = false;
    // the host's bypass: the dry input in a delay of the same length, and the crossfade
    static constexpr int partLen = 512;
    std::vector<float> dryRing, dryPart;
    int dryPos = 0;
    float bypassG = 0.0f;
    bool bypassSet = false;
    int activeView = -1;                          // what is heard now: source, mono, headphone preview (changes at a block edge, in a fade)

    // Meters
    std::array<std::atomic<float>, numOut> meters;
    std::atomic<float> grHold { 1.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Upmix71AudioProcessor)
};
