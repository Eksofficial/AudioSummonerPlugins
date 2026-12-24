#pragma once

// Copyright 2016 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// 
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
// 
// See http://creativecommons.org/licenses/MIT/ for more information.
// Changed for Conclave: joined into one header, conditions resolved, brand names in comments removed.

#include "engine.h"
#include "twist_tuning.h"
#include "../util/parameter_interpolator.h"
#include "../config.h"
#include "../oscillator/sine_oscillator.h"
#include "../downsampler/4x_downsampler.h"

// Classic 2-op FM, as found in the original, Rings and Elements.
// OUT: FM carrier. AUX: sub-oscillator (half frequency, PM'd by the carrier).
// alt firmware, stereo mode: the carrier is panned to 0.4 and the sub to 0.6 -
// a gentle octave-spread kept near centre.



namespace legion {
  
class FMEngine : public Engine {
 public:
  // NARROW by default since 2026-10: TWIST detunes the modulator +/-1
  // semitone around the HARMONICS ratio instead of +/-12, chosen by ear
  // (fm_engine.cc). The build-wide LEGION_BUILD_TWIST_TUNING_RANGE no longer
  // applies to this engine; set_twist_tuning() still overrides per instance.
  FMEngine() : twist_tuning_(TWIST_TUNING_NARROW) { }
  ~FMEngine() { }

  // Which TWIST span this INSTANCE uses. Registration runs before Voice::Init
  // (voice.cc calls LEGION_REGISTER_ENGINES and only then Init on each
  // registered engine), and neither Init() nor Reset() touches this, so a
  // generated config can register the same engine class more than once and
  // give each copy a different span.
  void set_twist_tuning(TwistTuning mode) { twist_tuning_ = mode; }
  
  virtual void Init(legion_util::BufferAllocator* allocator);
  virtual void Reset();
  virtual void LoadUserData(const uint8_t* user_data) { }
  virtual void Render(const EngineParameters& parameters,
      float* out,
      float* aux,
      size_t size,
      bool* already_enveloped);
  virtual bool stereo_capable() const { return kStereoPair; }
  virtual bool linear_tzfm_capable() const { return true; }
  virtual bool fast_fm_capable() const { return true; }

 private:
  template<bool process_hard_sync>
  void RenderInternal(
      const EngineParameters& parameters,
      float* out,
      float* aux,
      size_t size,
      bool* already_enveloped);

  uint32_t carrier_phase_;
  uint32_t modulator_phase_;
  uint32_t sub_phase_;
  
  float previous_carrier_frequency_;
  float previous_modulator_frequency_;
  float previous_amount_;
  float previous_feedback_;
  float previous_sample_;
  
  float sub_fir_;
  float carrier_fir_;
  
  TwistTuning twist_tuning_;

  DISALLOW_COPY_AND_ASSIGN(FMEngine);
};

}  // namespace legion

// Classic 2-op FM found in the original, Rings and Elements.
// OUT: FM carrier. AUX: sub-oscillator (half frequency, PM'd by the carrier).
// alt firmware, stereo mode: the carrier is panned to 0.4 and the sub to 0.6 -
// a gentle octave-spread kept near centre.




namespace legion {

using namespace legion_util;

inline void FMEngine::Init(BufferAllocator* allocator) {
  carrier_phase_ = 0;
  modulator_phase_ = 0;
  sub_phase_ = 0;

  previous_carrier_frequency_ = a0;
  previous_modulator_frequency_ = a0;
  previous_amount_ = 0.0f;
  previous_feedback_ = 0.0f;
  previous_sample_ = 0.0f;
  sub_fir_ = 0.0f;
  carrier_fir_ = 0.0f;
}

inline void FMEngine::Reset() {
  
}

inline void FMEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
    RenderInternal<false>(parameters, out, aux, size, already_enveloped);
}

template<bool process_hard_sync>
inline void FMEngine::RenderInternal(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  uint32_t hard_sync = 0;
  
  // 4x oversampling
  const float note = parameters.note - 24.0f;
  
  const float stock_ratio = Interpolate(
      lut_fm_frequency_quantizer,
      parameters.harmonics,
      128.0f);
#ifndef LEGION_TWIST_FM_NARROW_SEMITONES
#define LEGION_TWIST_FM_NARROW_SEMITONES 1.0f
#endif
  const float ratio = TwistSpanAroundSemitones(
      twist_tuning_, parameters.twist, stock_ratio, 12.0f,
      LEGION_TWIST_FM_NARROW_SEMITONES);
  
  float modulator_note = note + ratio;
  float target_modulator_frequency = NoteToFrequency(modulator_note);
  CONSTRAIN(target_modulator_frequency, 0.0f, 0.5f);

  // Reduce the maximum FM index for high pitched notes, to prevent aliasing.
  float hf_taming = 1.0f - (modulator_note - 72.0f) * 0.025f;
  CONSTRAIN(hf_taming, 0.0f, 1.0f);
  hf_taming *= hf_taming;
  
  const float target_carrier_frequency = NoteToFrequency(note);
  ParameterInterpolator carrier_frequency(
      &previous_carrier_frequency_, target_carrier_frequency, size);
  ParameterInterpolator modulator_frequency(
      &previous_modulator_frequency_, target_modulator_frequency, size);
  ParameterInterpolator amount_modulation(
      &previous_amount_,
      2.0f * parameters.timbre * parameters.timbre * hf_taming,
      size);
  ParameterInterpolator feedback_modulation(
      &previous_feedback_, 2.0f * parameters.morph - 1.0f, size);
  Downsampler carrier_downsampler(&carrier_fir_);
  Downsampler sub_downsampler(&sub_fir_);

  // Equal-power pan gains for the stereo octave-spread, computed once at
  // control rate. The carrier sits slightly left of centre, the sub slightly
  // right.
  float carrier_left = 0.0f;
  float carrier_right = 0.0f;
  float sub_left = 0.0f;
  float sub_right = 0.0f;
  if ((kStereoPair)) {
    StereoPanGains(0.4f, &carrier_left, &carrier_right);
    StereoPanGains(0.6f, &sub_left, &sub_right);
  }

  if (parameters.frequency_offset) {
    const float modulator_ratio = target_modulator_frequency /
        (target_carrier_frequency > 1.0e-9f
            ? target_carrier_frequency
            : 1.0e-9f);
    const float* frequency_offset = parameters.frequency_offset;
    while (size--) {
      if (process_hard_sync) {
        if (hard_sync & 1) {
          carrier_phase_ = 0;
          modulator_phase_ = 0;
          sub_phase_ = 0;
          previous_sample_ = 0.0f;
        }
        hard_sync >>= 1;
      }
      const float max_uint32 = 4294967296.0f;
      const float amount = amount_modulation.Next();
      const float feedback = feedback_modulation.Next();
      const float phase_feedback =
          feedback < 0.0f ? 0.5f * feedback * feedback : 0.0f;
      const float modulator_fb =
          feedback > 0.0f ? 0.25f * feedback * feedback : 0.0f;

      // Four internal samples are rendered per output sample, so both the
      // carrier and its audio-rate displacement are expressed per internal
      // step. Bound the modulator base to 1/3 Nyquist once here: its negative-
      // feedback multiplier is in [0.5, 1.5], which then guarantees every
      // signed inner increment remains representable without four costly
      // floating-point clamp/compare sequences in the oversampling loop.
      const float root_offset = *frequency_offset++ * 0.25f;
      float carrier = carrier_frequency.Next() + root_offset;
      float modulator =
          modulator_frequency.Next() + root_offset * modulator_ratio;
      CONSTRAIN(carrier, -0.5f, 0.499999f);
      CONSTRAIN(modulator, -0.333332f, 0.333332f);
      const int32_t carrier_increment =
          static_cast<int32_t>(max_uint32 * carrier);

      for (size_t j = 0; j < kOversampling; ++j) {
        const int32_t modulator_increment = static_cast<int32_t>(
            max_uint32 * modulator *
            (1.0f + previous_sample_ * phase_feedback));
        modulator_phase_ += modulator_increment;
        carrier_phase_ += carrier_increment;
        sub_phase_ += carrier_increment / 2;
        const float modulator_sample = SinePM(
            modulator_phase_, modulator_fb * previous_sample_);
        const float carrier_sample = SinePM(
            carrier_phase_, amount * modulator_sample);
        const float sub_sample = SinePM(
            sub_phase_, amount * carrier_sample * 0.25f);
        ONE_POLE(previous_sample_, carrier_sample, 0.05f);
        carrier_downsampler.Accumulate(j, carrier_sample);
        sub_downsampler.Accumulate(j, sub_sample);
      }

      if ((kStereoPair)) {
        const float c = carrier_downsampler.Read();
        const float s = sub_downsampler.Read();
        *out++ = c * carrier_left + s * sub_left;
        *aux++ = c * carrier_right + s * sub_right;
      } else {
        *out++ = carrier_downsampler.Read();
        *aux++ = sub_downsampler.Read();
      }
    }
    return;
  }

  // Preserve Emilie's unsigned 4x path byte-for-byte whenever audio-rate
  // linear FM is inactive. Two-op FM is already the most expensive factory
  // engine, so paying signed-frequency overhead merely because the firmware
  // supports TZFM can push an otherwise stock patch over its deadline.
  while (size--) {
    if (process_hard_sync) {
      if (hard_sync & 1) {
        // Reset the complete oscillator relationship at the output-sample
        // boundary. Keep the downsampler histories intact so the reset is
        // filtered by the existing 4x reconstruction path.
        carrier_phase_ = 0;
        modulator_phase_ = 0;
        sub_phase_ = 0;
        previous_sample_ = 0.0f;
      }
      hard_sync >>= 1;
    }
    const float max_uint32 = 4294967296.0f;
    const float amount = amount_modulation.Next();
    const float feedback = feedback_modulation.Next();
    float phase_feedback = feedback < 0.0f ? 0.5f * feedback * feedback : 0.0f;
    const uint32_t carrier_increment = static_cast<uint32_t>(
        max_uint32 * carrier_frequency.Next());
    float _modulator_frequency = modulator_frequency.Next();

    for (size_t j = 0; j < kOversampling; ++j) {
      modulator_phase_ += static_cast<uint32_t>(
          max_uint32 * _modulator_frequency *
          (1.0f + previous_sample_ * phase_feedback));
      carrier_phase_ += carrier_increment;
      sub_phase_ += carrier_increment >> 1;
      float modulator_fb = feedback > 0.0f ? 0.25f * feedback * feedback : 0.0f;
      float modulator = SinePM(
          modulator_phase_, modulator_fb * previous_sample_);
      float carrier = SinePM(carrier_phase_, amount * modulator);
      float sub = SinePM(sub_phase_, amount * carrier * 0.25f);
      ONE_POLE(previous_sample_, carrier, 0.05f);
      carrier_downsampler.Accumulate(j, carrier);
      sub_downsampler.Accumulate(j, sub);
    }
    
    if ((kStereoPair)) {
      const float c = carrier_downsampler.Read();
      const float s = sub_downsampler.Read();
      *out++ = c * carrier_left + s * sub_left;
      *aux++ = c * carrier_right + s * sub_right;
    } else {
      *out++ = carrier_downsampler.Read();
      *aux++ = sub_downsampler.Read();
    }
  }
}

}  // namespace legion
