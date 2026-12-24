#include "ConclaveProcessor.h"
#include "ConclaveEditor.h"

namespace
{
    template <class D> auto playOn (D& d, bool on, int) -> decltype (d.play (on), true) { d.play (on); return true; }
    template <class D> bool playOn (D&, bool, long) { return false; }
    template <class D> constexpr auto canPlay (int) -> decltype (std::declval<D&>().play (true), true) { return true; }
    template <class D> constexpr bool canPlay (long) { return false; }
}

ConclaveProcessor::ConclaveProcessor()
{
    for (int i = 0; i < cnc::kNumParams; ++i)
    {
        par[(size_t) i] = apvts.getParameter (cnc::control (i).id);
        // the kit gives every continuous parameter steps of 0.01, too coarse for dials of 0..1 and times of 2 ms: this instrument's are smooth
        if (auto* f = dynamic_cast<juce::AudioParameterFloat*> (par[(size_t) i]); f != nullptr && cnc::control (i).step < 1.0f) { f->range.interval = 0.0f; f->setValueNotifyingHost (f->convertTo0to1 (cnc::control (i).def)); }   // and the start value is no longer rounded either
    }
    push();
    startTimerHz (5);
}

void ConclaveProcessor::begin (int c) { if (c < cnc::kNumParams && par[(size_t) c] != nullptr) par[(size_t) c]->beginChangeGesture(); }
void ConclaveProcessor::end (int c)   { if (c < cnc::kNumParams && par[(size_t) c] != nullptr) par[(size_t) c]->endChangeGesture(); }
void ConclaveProcessor::setValue (int c, float v)
{
    const auto& p = cnc::control (c); v = juce::jlimit (p.lo, p.hi, v); if (p.step >= 1) v = std::round (v);
    if (c < cnc::kNumParams) { if (auto* q = par[(size_t) c]) q->setValueNotifyingHost (q->convertTo0to1 (v)); }
    else if (st.get (c) != v) { st.set (c, v); push(); }
}
void ConclaveProcessor::playGesture (bool on) { playOn (engine(), on, 0); }
float ConclaveProcessor::gestureProgress() const { return const_cast<ConclaveProcessor*> (this)->engine().gestureProgress(); }
bool ConclaveProcessor::gestureReady() const { return canPlay<cnc::Dsp> (0); }

void ConclaveProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m)
{
    if (auto* h = getPlayHead()) if (auto pos = h->getPosition()) if (auto t = pos->getBpm()) bpm.store (*t);
    keys.processNextMidiBuffer (m, 0, b.getNumSamples(), true);
    Base::processBlock (b, m);
}

void ConclaveProcessor::timerCallback()
{
    engine().service();
    cnc::SpiritCodex::buildWanted();            // about 40 ms for a new table, once; moves to the background thread with the sounds
    if (engine().needsPrepare() && getSampleRate() > 0) { suspendProcessing (true); prepareToPlay (getSampleRate(), getBlockSize()); suspendProcessing (false); }
}

juce::AudioProcessorEditor* ConclaveTraits::createEditor (sk::SkProcessorBase& p) { return cnc::ui::makeWindow (static_cast<ConclaveProcessor&> (p)); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ConclaveProcessor(); }
