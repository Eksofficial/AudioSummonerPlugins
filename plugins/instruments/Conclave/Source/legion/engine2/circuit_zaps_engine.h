#pragma once

// Copyright 2026 Lyle Mills.
// SPDX-License-Identifier: MIT
// Changed for Conclave: joined into one header, conditions resolved, brand names in comments removed.

#include "../engine/engine.h"
#include "../config.h"
#include "../oscillator/sine_oscillator.h"
#include "../util/dsp.h"
#include "../util/random.h"
#include <algorithm>

namespace legion {

class CircuitZapsEngine : public Engine {
 public:
  CircuitZapsEngine() = default;
  ~CircuitZapsEngine() { }

  virtual void Init(legion_util::BufferAllocator* allocator);
  virtual void Reset();
  virtual void LoadUserData(const uint8_t* user_data) { }
  virtual void Render(const EngineParameters& parameters,
      float* out,
      float* aux,
      size_t size,
      bool* already_enveloped);
  virtual bool stereo_capable() const { return true; }
  virtual bool fast_fm_capable() const { return true; }

  // Qualified separately from the original catalog's CPU policy.
  virtual bool linear_tzfm_capable() const { return true; }

 private:
  float phase_a_;
  float phase_b_;
  float body_envelope_;
  float sweep_ratio_;
  float spark_envelope_;
  float spark_lowpass_;
  float spark_lowpass_aux_;
  float out_dc_;
  float aux_dc_;

  DISALLOW_COPY_AND_ASSIGN(CircuitZapsEngine);
};

}  // namespace legion

// Falling-pitch electronic percussion with crossed and ring-modulated topologies.




namespace legion {

using namespace std;
using namespace legion_util;

namespace {

inline float CircuitNoise() {
  return 2.0f * Random::GetFloat() - 1.0f;
}

inline float CircuitDecayCoefficient(float seconds) {
  return 1.0f - 1.0f / max(2.0f, seconds * kSampleRate);
}

inline float Triangle(float phase) {
  const float ramp = phase < 0.5f ? phase : 1.0f - phase;
  return 4.0f * ramp - 1.0f;
}

inline float CircuitSoftClip(float value, float drive) {
  const float x = value * drive;
  return x / (1.0f + fabsf(x));
}

}  // namespace

inline void CircuitZapsEngine::Init(BufferAllocator* allocator) {
  (void) allocator;
  Reset();
}

inline void CircuitZapsEngine::Reset() {
  phase_a_ = 0.0f;
  phase_b_ = 0.0f;
  body_envelope_ = 0.0f;
  sweep_ratio_ = 1.0f;
  spark_envelope_ = 0.0f;
  spark_lowpass_ = 0.0f;
  spark_lowpass_aux_ = 0.0f;
  out_dc_ = 0.0f;
  aux_dc_ = 0.0f;
}

inline void CircuitZapsEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  *already_enveloped = true;

  const bool stereo = parameters.stereo;
  if (parameters.trigger & TRIGGER_RISING_EDGE) {
    const float accent = 0.30f + 0.70f * parameters.accent;
    body_envelope_ = accent;
    // Even the counter-clockwise end falls by a fifth. This keeps the voice
    // firmly in swept-percussion territory instead of duplicating a general
    // purpose analog tom at the bottom of the control.
    const float sweep_depth = 7.0f + 41.0f * parameters.timbre *
        parameters.timbre;
    sweep_ratio_ = SemitonesToRatio(sweep_depth);
    spark_envelope_ = accent;
    phase_a_ = 0.0f;
    phase_b_ = 0.0f;
  }

  const float base = min(0.12f, NoteToFrequency(parameters.note));
  const float topology = parameters.harmonics;
  const float ratio = 1.35f + 2.15f * topology * topology;
  const float decay_time = 0.025f + 1.20f * parameters.morph *
      parameters.morph;
  // TWIST straight through: every use below scales with charge again (the
  // spark mix, the saturation blend, the spark's length and the drive), so
  // squaring it as well left the bottom quarter of the knob inaudible
  // (Palette screen review, 2026-11-30).
  const float charge = parameters.twist;
  const float body_decay = CircuitDecayCoefficient(decay_time);
  const float sweep_decay = CircuitDecayCoefficient(
      0.004f + 0.110f * parameters.timbre);
  const float spark_decay = CircuitDecayCoefficient(0.0008f + 0.026f * charge);
  const float drive = 1.2f + 7.0f * charge;

  for (size_t i = 0; i < size; ++i) {
    float frequency_a = min(0.235f, base * sweep_ratio_);
    float frequency_b = min(0.235f, frequency_a * ratio);
    if (parameters.frequency_offset) {
      frequency_a = TzfmLimit((base + parameters.frequency_offset[i]) * sweep_ratio_, 0.235f);
      frequency_b = TzfmLimit(frequency_a * ratio, 0.235f);
    }
    phase_a_ += frequency_a;
    phase_a_ = TzfmWrap(phase_a_);
    phase_b_ += frequency_b;
    phase_b_ = TzfmWrap(phase_b_);

    const float sine = SineNoWrap(phase_a_);
    const float partner = 0.68f * SineNoWrap(phase_b_) +
        0.32f * Triangle(phase_b_);
    const float dual = 0.72f * sine + 0.42f * partner;
    const float ring = sine * partner;
    const float axis = topology * 2.0f;
    const float voice = axis < 1.0f
        ? sine + (dual - sine) * axis
        : dual + (ring - dual) * (axis - 1.0f);

    const float noise_left = CircuitNoise();
    spark_lowpass_ += 0.12f * (noise_left - spark_lowpass_);
    const float spark_left =
        (noise_left - spark_lowpass_) * spark_envelope_;
    if (stereo) {
      const float noise_right = CircuitNoise();
      spark_lowpass_aux_ +=
          0.12f * (noise_right - spark_lowpass_aux_);
      const float spark_right =
          (noise_right - spark_lowpass_aux_) * spark_envelope_;

      // Cross the two oscillator identities across the field. Width grows
      // with Topology, so the single swept sine begins focused and the
      // crossed/ring-modulated circuits open outward.
      const float side = 0.30f * topology * (sine - partner);
      const float clean_left = (voice + side) * body_envelope_;
      const float clean_right = (voice - side) * body_envelope_;
      const float driven_left = clean_left + 0.68f * charge * spark_left;
      const float driven_right = clean_right + 0.68f * charge * spark_right;
      const float saturated_left = 1.45f * CircuitSoftClip(driven_left, drive);
      const float saturated_right = 1.45f * CircuitSoftClip(driven_right, drive);
      const float dirty_left =
          driven_left + charge * (saturated_left - driven_left);
      const float dirty_right =
          driven_right + charge * (saturated_right - driven_right);
      out_dc_ += 0.001f * (dirty_left - out_dc_);
      aux_dc_ += 0.001f * (dirty_right - aux_dc_);
      out[i] = 0.58f * (dirty_left - out_dc_);
      aux[i] = 0.58f * (dirty_right - aux_dc_);
    } else {
      const float clean = voice * body_envelope_;
      const float driven_input = clean + 0.68f * charge * spark_left;
      const float saturated = 1.45f * CircuitSoftClip(driven_input, drive);
      const float dirty =
          driven_input + charge * (saturated - driven_input);
      const float aux_sample = 0.72f * clean + 0.28f * spark_left;
      out_dc_ += 0.001f * (dirty - out_dc_);
      aux_dc_ += 0.001f * (aux_sample - aux_dc_);
      // The previous prototype hit full-scale for much of the upper Charge
      // range. This trim keeps soft saturation audible without PCM clipping.
      out[i] = 0.62f * (dirty - out_dc_);
      aux[i] = aux_sample - aux_dc_;
    }

    body_envelope_ *= body_decay;
    sweep_ratio_ += (1.0f - sweep_decay) * (1.0f - sweep_ratio_);
    spark_envelope_ *= spark_decay;
  }
}

}  // namespace legion
