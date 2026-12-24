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
#include "../oscillator/variable_saw_oscillator.h"
#include "../oscillator/variable_shape_oscillator.h"
#include "../config.h"
#include "../util/parameter_interpolator.h"
#include <algorithm>

// The production the original virtual-analog voice (the former VA_VARIANT 2).



namespace legion {
  
class VirtualAnalogEngine : public Engine {
 public:
  VirtualAnalogEngine() = default;
  ~VirtualAnalogEngine() { }
  
  virtual void Init(legion_util::BufferAllocator* allocator);
  virtual void Reset();
  virtual void LoadUserData(const uint8_t* user_data) { }
  virtual void Render(const EngineParameters& parameters,
      float* out,
      float* aux,
      size_t size,
      bool* already_enveloped);
  // OUT/AUX carry L/R when stereo is requested: the engine's saw and sync
  // square are panned across the field, and the monster-sync AUX is dropped.
  virtual bool stereo_capable() const { return kStereoPair; }
  virtual bool linear_tzfm_capable() const { return true; }
  virtual bool fast_fm_capable() const { return true; }

 private:
  float ComputeDetuning(float detune) const;
  
  VariableShapeOscillator primary_;
  VariableShapeOscillator auxiliary_;

  VariableShapeOscillator sync_;
  VariableSawOscillator variable_saw_;

  float auxiliary_amount_;
  float xmod_amount_;
  float* temp_buffer_;
  
  DISALLOW_COPY_AND_ASSIGN(VirtualAnalogEngine);
};

}  // namespace legion

// The production the original virtual-analog voice (the former VA_VARIANT 2).




#define LEGION_HARD_SYNC_EVENTS(parameters) 0u

namespace legion {

using namespace std;
using namespace legion_util;

inline void VirtualAnalogEngine::Init(BufferAllocator* allocator) {
  primary_.Init();
  auxiliary_.Init();
  auxiliary_.set_master_phase(0.25f);
  sync_.Init();
  variable_saw_.Init();
  
  auxiliary_amount_ = 0.0f;
  xmod_amount_ = 0.0f;
  
  temp_buffer_ = allocator->Allocate<float>(kMaxBlockSize);
}

inline void VirtualAnalogEngine::Reset() {
  
}

const float intervals[5] = {
  0.0f, 7.01f, 12.01f, 19.01f, 24.01f
};

inline float Squash(float x) {
  return x * x * (3.0f - 2.0f * x);
}

inline float VirtualAnalogEngine::ComputeDetuning(float detune) const {
  detune = 2.05f * detune - 1.025f;
  CONSTRAIN(detune, -1.0f, 1.0f);
  
  float sign = detune < 0.0f ? -1.0f : 1.0f;
  detune = detune * sign * 3.9999f;
  MAKE_INTEGRAL_FRACTIONAL(detune);
  
  float a = intervals[detune_integral];
  float b = intervals[detune_integral + 1];
  return (a + (b - a) * Squash(Squash(detune_fractional))) * sign;
}

inline void VirtualAnalogEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {


  // 1 = variable square controlled by TIMBRE.
  // 2 = variable saw controlled by MORPH.
  // OUT = 1 + 2.
  // AUX = dual variable waveshape controlled by MORPH, self sync by TIMBRE.
  // In stereo mode OUT/AUX become L/R: the same per-oscillator gains, but the
  // saw (which carries the HARMONICS detune) is panned right-of-center and the
  // square left-of-center. The monster-sync AUX render is skipped.

  const float sync_amount = parameters.timbre * parameters.timbre;
  const float auxiliary_detune = ComputeDetuning(parameters.harmonics);
  const float primary_f = NoteToFrequency(parameters.note);
  const float auxiliary_f = NoteToFrequency(parameters.note + auxiliary_detune);
  const float primary_sync_f = NoteToFrequency(
      parameters.note + sync_amount * 48.0f);
  const float auxiliary_sync_f = NoteToFrequency(
      parameters.note + auxiliary_detune + sync_amount * 48.0f);

  float auxiliary_frequency_offset[kMaxBlockSize];
  float primary_sync_frequency_offset[kMaxBlockSize];
  float auxiliary_sync_frequency_offset[kMaxBlockSize];
  const float auxiliary_ratio = auxiliary_f /
      (primary_f > 1.0e-9f ? primary_f : 1.0e-9f);
  const float primary_sync_ratio = primary_sync_f /
      (primary_f > 1.0e-9f ? primary_f : 1.0e-9f);
  const float auxiliary_sync_ratio = auxiliary_sync_f /
      (primary_f > 1.0e-9f ? primary_f : 1.0e-9f);
  if (parameters.frequency_offset) {
    for (size_t i = 0; i < size; ++i) {
      const float offset = parameters.frequency_offset[i];
      auxiliary_frequency_offset[i] = offset * auxiliary_ratio;
      primary_sync_frequency_offset[i] = offset * primary_sync_ratio;
      auxiliary_sync_frequency_offset[i] = offset * auxiliary_sync_ratio;
    }
  }

  float shape = parameters.morph * 1.5f;
  CONSTRAIN(shape, 0.0f, 1.0f);

  float pw = 0.5f + (parameters.morph - 0.66f) * 1.46f;
  CONSTRAIN(pw, 0.5f, 0.995f);
  
  // Render monster sync to AUX. Skipped in stereo, where AUX carries the saw's
  // right channel instead. primary_/auxiliary_ are only used here, so freezing
  // their phases in stereo has no audible effect on the OUT oscillators.
  if (!(kStereoPair)) {
    if (parameters.frequency_offset) {
      primary_.RenderLinearFm<true, false>(
          primary_f,
          primary_sync_f,
          pw,
          shape,
          0.0f,
          parameters.frequency_offset,
          primary_sync_frequency_offset,
          out,
          size,
          LEGION_HARD_SYNC_EVENTS(parameters));
      auxiliary_.RenderLinearFm<true, false>(
          auxiliary_f,
          auxiliary_sync_f,
          pw,
          shape,
          0.0f,
          auxiliary_frequency_offset,
          auxiliary_sync_frequency_offset,
          aux,
          size,
          LEGION_HARD_SYNC_EVENTS(parameters));
    } else {
    primary_.Render(
        primary_f,
        primary_sync_f,
        pw,
        shape,
        out,
        size,
        LEGION_HARD_SYNC_EVENTS(parameters));
    auxiliary_.Render(
        auxiliary_f,
        auxiliary_sync_f,
        pw,
        shape,
        aux,
        size,
        LEGION_HARD_SYNC_EVENTS(parameters));
    }
    for (size_t i = 0; i < size; ++i) {
      aux[i] = (aux[i] - out[i]) * 0.5f;
    }
  }

  // Render double varishape to OUT.
  float square_pw = 1.3f * parameters.timbre - 0.15f;
  CONSTRAIN(square_pw, 0.005f, 0.5f);
  
  const float square_sync_ratio = parameters.timbre < 0.5f
      ? 0.0f
      : (parameters.timbre - 0.5f) * (parameters.timbre - 0.5f) * 4.0f * 48.0f;
  
  const float square_gain = min(parameters.timbre * 8.0f, 1.0f);
  
  float saw_pw = parameters.morph < 0.5f
      ? parameters.morph + 0.5f
      : 1.0f - (parameters.morph - 0.5f) * 2.0f;
  saw_pw *= 1.1f;
  CONSTRAIN(saw_pw, 0.005f, 1.0f);
    
  float saw_shape = 10.0f - 21.0f * parameters.morph;
  CONSTRAIN(saw_shape, 0.0f, 1.0f);
  
  float saw_gain = 8.0f * (1.0f - parameters.morph);
  CONSTRAIN(saw_gain, 0.02f, 1.0f);
  
  const float square_sync_f = NoteToFrequency(
      parameters.note + square_sync_ratio);

  float square_sync_frequency_offset[kMaxBlockSize];
  if (parameters.frequency_offset) {
    const float square_ratio = square_sync_f /
        (primary_f > 1.0e-9f ? primary_f : 1.0e-9f);
    for (size_t i = 0; i < size; ++i) {
      square_sync_frequency_offset[i] =
          parameters.frequency_offset[i] * square_ratio;
    }
    sync_.RenderLinearFm<true, false>(
        primary_f,
        square_sync_f,
        square_pw,
        1.0f,
        0.0f,
        parameters.frequency_offset,
        square_sync_frequency_offset,
        temp_buffer_,
        size,
        LEGION_HARD_SYNC_EVENTS(parameters));
    variable_saw_.RenderLinearFm(
        auxiliary_f,
        saw_pw,
        saw_shape,
        auxiliary_frequency_offset,
        out,
        size,
        LEGION_HARD_SYNC_EVENTS(parameters));
  } else {
  
  sync_.Render(
      primary_f,
      square_sync_f,
      square_pw,
      1.0f,
      temp_buffer_,
      size,
      LEGION_HARD_SYNC_EVENTS(parameters));
  variable_saw_.Render(
      auxiliary_f,
      saw_pw,
      saw_shape,
      out,
      size,
      LEGION_HARD_SYNC_EVENTS(parameters));
  }
  
  float norm = 1.0f / (std::max(square_gain, saw_gain));
  const float oscillator_balance = parameters.twist;
  
  ParameterInterpolator square_gain_modulation(
      &auxiliary_amount_,
      square_gain * 0.6f * oscillator_balance * norm,
      size);

  ParameterInterpolator saw_gain_modulation(
      &xmod_amount_,
      saw_gain * (1.0f - oscillator_balance) * norm,
      size);

  if ((kStereoPair)) {
    // Pan the two oscillators across the field. Both interpolators are still
    // advanced once per sample, so auxiliary_amount_/xmod_amount_ end at the
    // same targets as in mono. The saw sits at 0.72 (it carries the HARMONICS
    // detune) and the square at 0.28.
    float saw_left, saw_right, square_left, square_right;
    StereoPanGains(0.72f, &saw_left, &saw_right);
    StereoPanGains(0.28f, &square_left, &square_right);
    for (size_t i = 0; i < size; ++i) {
      const float saw = out[i] * saw_gain_modulation.Next();
      const float square = square_gain_modulation.Next() * temp_buffer_[i];
      out[i] = saw * saw_left + square * square_left;
      aux[i] = saw * saw_right + square * square_right;
    }
  } else {
    for (size_t i = 0; i < size; ++i) {
      out[i] = out[i] * saw_gain_modulation.Next() + \
          square_gain_modulation.Next() * temp_buffer_[i];
    }
  }

}

}  // namespace legion

#undef LEGION_HARD_SYNC_EVENTS
