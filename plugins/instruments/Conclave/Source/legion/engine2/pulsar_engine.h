#pragma once

// Copyright 2026 Lyle Mills.
// SPDX-License-Identifier: MIT
// Changed for Conclave: joined into one header, conditions resolved, brand names in comments removed.

#include "../engine/engine.h"
#include "../config.h"
#include "../oscillator/sine_oscillator.h"
#include "../util/parameter_interpolator.h"
#include <algorithm>

// Pulsar synthesis engine.
// OUT: the main pulsaret train (cluster window x formant carrier). AUX: a
// second train whose cluster window is skew-complemented and offset by half
// a period, with a higher formant carrier. The two trains share a pitch but
// are otherwise decorrelated at matched gain, so stereo mode just relabels
// OUT/AUX as a left/right pair; the audio path is unchanged and Render()
// ignores EngineParameters::stereo.



namespace legion {

class PulsarEngine : public Engine {
 public:
  PulsarEngine() = default;
  ~PulsarEngine() { }

  virtual void Init(legion_util::BufferAllocator* allocator);
  virtual void Reset();
  virtual void LoadUserData(const uint8_t* user_data) { }
  virtual void Render(const EngineParameters& parameters,
      float* out,
      float* aux,
      size_t size,
      bool* already_enveloped);
  virtual bool linear_tzfm_capable() const { return true; }
  virtual bool fast_fm_capable() const { return true; }
  // The two pulsaret trains are inherently decorrelated (see header comment):
  // stereo mode just relabels the existing OUT/AUX pair as left/right.
  virtual bool stereo_capable() const { return true; }

 private:
  float phase_;
  float formant_;
  float duty_;
  float cluster_;
  float skew_;

  DISALLOW_COPY_AND_ASSIGN(PulsarEngine);
};

}  // namespace legion

// Pulsar synthesis engine.




namespace legion {

using namespace std;
using namespace legion_util;

namespace {

inline float FractionalPart(float value) {
  return value - static_cast<int>(value);
}

// A triangular pulse whose peak can move from an early pluck to a late swell.
// The final curve rounds the peak without calling an expensive transcendental.
inline float PulseWindow(float phase, float duty, float peak) {
  if (phase >= duty) {
    return 0.0f;
  }
  const float position = phase / duty;
  float envelope = position < peak
      ? position / peak
      : (1.0f - position) / (1.0f - peak);
  return envelope * (2.0f - envelope);
}

inline float ClusterWindow(
    float phase,
    float count,
    float duty,
    float peak,
    float offset) {
  const int lower_count = static_cast<int>(count);
  const float blend = count - static_cast<float>(lower_count);
  const float lower_phase = FractionalPart(
      phase * static_cast<float>(lower_count) + offset);
  const float upper_phase = FractionalPart(
      phase * static_cast<float>(lower_count + 1) + offset);
  const float lower = PulseWindow(lower_phase, duty, peak);
  const float upper = PulseWindow(upper_phase, duty, peak);
  return lower + (upper - lower) * blend;
}

}  // namespace

inline void PulsarEngine::Init(BufferAllocator* allocator) {
  Reset();
}

inline void PulsarEngine::Reset() {
  phase_ = 0.0f;
  formant_ = 1.0f;
  duty_ = 0.5f;
  cluster_ = 1.0f;
  skew_ = 0.5f;
}

inline void PulsarEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  if (parameters.trigger & TRIGGER_RISING_EDGE) {
    phase_ = 0.0f;
  }

  const float frequency = min(0.24f, NoteToFrequency(parameters.note));
  const float maximum_formant = max(1.0f, 0.225f / frequency);
  const float formant = min(
      maximum_formant,
      1.0f + 31.0f * parameters.harmonics * parameters.harmonics);
  const float duty = 0.055f + 0.89f * parameters.timbre * parameters.timbre;
  const float cluster = 1.0f + 3.0f * parameters.morph;
  const float skew = 0.12f + 0.76f * parameters.twist;

  ParameterInterpolator formant_modulation(&formant_, formant, size);
  ParameterInterpolator duty_modulation(&duty_, duty, size);
  ParameterInterpolator cluster_modulation(&cluster_, cluster, size);
  ParameterInterpolator skew_modulation(&skew_, skew, size);

  for (size_t i = 0; i < size; ++i) {
    const float current_formant = formant_modulation.Next();
    const float current_duty = duty_modulation.Next();
    const float current_cluster = cluster_modulation.Next();
    const float current_skew = skew_modulation.Next();

    float f = frequency + (parameters.frequency_offset
        ? parameters.frequency_offset[i]
        : 0.0f);
    CONSTRAIN(f, -0.24f, 0.24f);
    phase_ += f;
    if (phase_ >= 1.0f) {
      phase_ -= 1.0f;
    } else if (phase_ < 0.0f) {
      phase_ += 1.0f;
    }

    const float main_window = ClusterWindow(
        phase_, current_cluster, current_duty, current_skew, 0.0f);
    const float aux_window = ClusterWindow(
        phase_, current_cluster, current_duty, 1.0f - current_skew, 0.5f);

    const float carrier_phase = FractionalPart(phase_ * current_formant);
    const float aux_formant = min(maximum_formant, current_formant + 0.5f);
    const float aux_carrier_phase = FractionalPart(phase_ * aux_formant);
    out[i] = 0.78f * main_window * SineNoWrap(carrier_phase);
    aux[i] = 0.78f * aux_window * SineNoWrap(aux_carrier_phase);
  }
}

}  // namespace legion
