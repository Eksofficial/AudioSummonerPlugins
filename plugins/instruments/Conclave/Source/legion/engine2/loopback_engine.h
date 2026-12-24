#pragma once

// Copyright 2026 Lyle Mills.
// SPDX-License-Identifier: MIT
// Changed for Conclave: joined into one header, conditions resolved, brand names in comments removed.

#include "../engine/engine.h"
#include "../config.h"
#include "../oscillator/sine_oscillator.h"
#include "../util/parameter_interpolator.h"
#include <algorithm>
#include <cmath>

// Normalized feedback-amplitude-modulation engine.



namespace legion {

// MORPH drives phase feedback into the feedback oscillator, in cycles at full
// index. This is the classic feedback-operator sweep (sine -> bright buzz) and
// is a far stronger timbral lever than the spectral tilt it replaced, which
// barely perturbed the AM depth.
const float kLoopbackFeedbackDepth = 0.5f;

// OUT: AM carrier body (main). AUX: sideband product. In stereo mode OUT/AUX
// become L/R and the two components are panned apart (main to 0.35, sidebands
// to 0.65), each keeping its own scale so the timbre is preserved; both reach
// both channels so a mono sum stays in phase.
class LoopbackEngine : public Engine {
 public:
  LoopbackEngine() = default;
  ~LoopbackEngine() { }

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
  virtual bool stereo_capable() const { return kStereoPair; }

 private:
  float carrier_phase_;
  float feedback_phase_;
  float feedback_state_;
  float fb_osc_;
  float ratio_;
  float depth_;
  float morph_;
  float polarity_;

  DISALLOW_COPY_AND_ASSIGN(LoopbackEngine);
};

}  // namespace legion

// Normalized feedback-amplitude-modulation engine.




namespace legion {

using namespace std;
using namespace legion_util;

inline void LoopbackEngine::Init(BufferAllocator* allocator) {
  Reset();
}

inline void LoopbackEngine::Reset() {
  carrier_phase_ = 0.0f;
  feedback_phase_ = 0.0f;
  feedback_state_ = 0.0f;
  fb_osc_ = 0.0f;
  ratio_ = 1.0f;
  depth_ = 0.0f;
  morph_ = 0.0f;
  polarity_ = 0.0f;
}

inline void LoopbackEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  if (parameters.trigger & TRIGGER_RISING_EDGE) {
    feedback_state_ = 0.0f;
    fb_osc_ = 0.0f;
    carrier_phase_ = 0.0f;
    feedback_phase_ = 0.0f;
  }

  const float frequency = min(0.24f, NoteToFrequency(parameters.note));
  const float ratio = 0.5f + 7.5f * \
      parameters.harmonics * parameters.harmonics;
  const float depth = 0.98f * parameters.timbre * parameters.timbre;
  const float polarity = 2.0f * parameters.twist - 1.0f;

  // MORPH sets the phase-feedback index of the feedback oscillator.
  const float morph = kLoopbackFeedbackDepth * parameters.morph;

  ParameterInterpolator ratio_modulation(&ratio_, ratio, size);
  ParameterInterpolator depth_modulation(&depth_, depth, size);
  ParameterInterpolator morph_modulation(&morph_, morph, size);
  ParameterInterpolator polarity_modulation(&polarity_, polarity, size);

  // The AM carrier body and the sideband product are genuinely different
  // signals, so in stereo they are panned apart (main to 0.35, sidebands to
  // 0.65) while each keeps its own scale. Both components reach both channels
  // (equal-power), so a mono sum stays in phase.
  float main_left, main_right, sideband_left, sideband_right;
  StereoPanGains(0.35f, &main_left, &main_right);
  StereoPanGains(0.65f, &sideband_left, &sideband_right);

  for (size_t i = 0; i < size; ++i) {
    const float current_ratio = ratio_modulation.Next();
    const float current_depth = depth_modulation.Next();
    const float current_morph = morph_modulation.Next();
    const float current_polarity = polarity_modulation.Next();

    float root_frequency = frequency + (parameters.frequency_offset
        ? parameters.frequency_offset[i]
        : 0.0f);
    CONSTRAIN(root_frequency, -0.24f, 0.24f);
    float feedback_frequency = root_frequency * current_ratio;
    CONSTRAIN(feedback_frequency, -0.24f, 0.24f);
    carrier_phase_ += root_frequency;
    if (carrier_phase_ >= 1.0f) {
      carrier_phase_ -= 1.0f;
    } else if (carrier_phase_ < 0.0f) {
      carrier_phase_ += 1.0f;
    }
    feedback_phase_ += feedback_frequency;
    if (feedback_phase_ >= 1.0f) {
      feedback_phase_ -= 1.0f;
    } else if (feedback_phase_ < 0.0f) {
      feedback_phase_ += 1.0f;
    }

    const float carrier = SineNoWrap(carrier_phase_);
    // The feedback oscillator phase-modulates itself: as MORPH raises the
    // index, its sine progressively gains harmonics, so the signal that
    // regenerates through the loop carries real spectral variety instead of
    // the single partial the tilt filter had to work with.
    float modulated_phase = feedback_phase_ + current_morph * fb_osc_;
    modulated_phase -= floorf(modulated_phase);
    const float feedback_carrier = SineNoWrap(modulated_phase);
    fb_osc_ = feedback_carrier;

    const float magnitude = fabsf(feedback_state_);
    float shaped_feedback;
    if (current_polarity < 0.0f) {
      shaped_feedback = feedback_state_ + (-magnitude - feedback_state_) * \
          -current_polarity;
    } else {
      shaped_feedback = feedback_state_ + (magnitude - feedback_state_) * \
          current_polarity;
    }

    // Dividing by 1 + depth makes [-1, 1] an invariant range for the
    // recursive state. This remains stable even at maximum feedback.
    const float normalization = 1.0f / (1.0f + current_depth);
    const float envelope = (1.0f + \
        current_depth * shaped_feedback) * normalization;
    float recursive = feedback_carrier * envelope;
    CONSTRAIN(recursive, -1.0f, 1.0f);
    feedback_state_ = recursive;

    const float main = carrier * envelope;
    const float sidebands = carrier * current_depth * \
        shaped_feedback * normalization;
    if ((kStereoPair)) {
      const float body = 0.9f * main;
      const float sideband_signal = 1.55f * sidebands;
      out[i] = body * main_left + sideband_signal * sideband_left;
      aux[i] = body * main_right + sideband_signal * sideband_right;
    } else {
      out[i] = 0.9f * main;
      aux[i] = 1.55f * sidebands;
    }
  }
}

}  // namespace legion
