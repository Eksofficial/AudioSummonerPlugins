#pragma once
// Conclave: the kit's processor with Conclave's own: the state (everything saved that is not a host parameter), one address for every control
// (host parameter or soft control), and what the window asks of the engine. All of it is message thread only, except what the kit calls.
#include "SkProcessor.h"
#include "ConclaveDsp.h"
#include "ConclaveEngines.h"

struct ConclaveTraits
{
    using Dsp = cnc::Dsp;
    using View = cnc::View;
    static constexpr bool isInstrument = true, kLink = true, kSnapToggles = true, kSanitizeInput = true, kAftertouch = true, hasMemory = false;
    static constexpr float kDefaultUiScale = 1.0f;
    static constexpr int kNumParams = cnc::kNumParams, kCeilingParam = cnc::pCeiling;
    static const sk::ParamInfo* params() { return cnc::controls(); }
    static const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p { { "Plain", {} } }; return p; }
    static const char* name() { return "Conclave"; }
    static double tailSeconds() { return 30.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
};

class ConclaveProcessor : public sk::SkProcessor<ConclaveTraits>, private juce::Timer
{
public:
    using Base = sk::SkProcessor<ConclaveTraits>;
    ConclaveProcessor();
    ~ConclaveProcessor() override { stopTimer(); }

    // ---- every control by its one index: 0..kNumParams-1 a host parameter, above that a soft control in the state
    float value (int c) const { return c < cnc::kNumParams ? getParam (c) : st.get (c); }
    void begin (int c);                         // a drag starts: one gesture for the host
    void setValue (int c, float v);
    void end (int c);
    void change (int c, float v) { begin (c); setValue (c, v); end (c); }

    const cnc::State& state() const { return st; }
    template <class F> void edit (F&& f) { f (st); push(); }

    // the window's questions and wishes
    cnc::Dsp& engine() { return const_cast<cnc::Dsp&> (engineForUi()); }
    void playGesture (bool on);
    float gestureProgress() const;              // 0..1, -1 = none
    bool gestureReady() const;                  // false while the engine has no gesture yet
    double tempo() const { return bpm.load(); }
    juce::MidiKeyboardState keys;               // notes from the window's keyboard

    void prepareToPlay (double sr, int block) override { Base::prepareToPlay (sr, block); engine().service(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

private:
    void push() { engine().setState (st); }
    void timerCallback() override;
    cnc::State st;
    std::atomic<double> bpm { 120.0 };
    std::array<juce::RangedAudioParameter*, cnc::kNumParams> par {};
};
