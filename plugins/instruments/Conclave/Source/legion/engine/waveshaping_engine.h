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
#include "../oscillator/oscillator.h"
#include "../util/parameter_interpolator.h"
#include "../util/dsp_util.h"
#include "../config.h"
#include "../oscillator/sine_oscillator.h"
#include "../resources.h"
#include <algorithm>

// Slope -> Waveshaper -> Wavefolder.



namespace legion {

// OUT: wavefolder (lut_fold). AUX: sine/overtone blend of the second folder
// table (lut_fold_2). In stereo mode OUT/AUX become L/R and the AUX overtone
// blend is dropped: the two folder tables are panned apart instead (fold to
// 0.25, fold_2 to 0.75), so each channel carries a different fold of the same
// index while both remain in phase for a mono sum.
class WaveshapingEngine : public Engine {
 public:
  WaveshapingEngine() = default;
  ~WaveshapingEngine() { }
  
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
  Oscillator slope_;
  Oscillator triangle_;
  float previous_shape_;
  float previous_wavefolder_gain_;
  float previous_overtone_gain_;
  
  DISALLOW_COPY_AND_ASSIGN(WaveshapingEngine);
};

}  // namespace legion

// Slope -> Waveshaper -> Wavefolder.





#define LEGION_HARD_SYNC_EVENTS(parameters) 0u

namespace legion {

using namespace std;
using namespace legion_util;

inline void WaveshapingEngine::Init(BufferAllocator* allocator) {
  slope_.Init();
  triangle_.Init();
  previous_shape_ = 0.0f;
  previous_wavefolder_gain_ = 0.0f;
  previous_overtone_gain_ = 0.0f;
}

inline void WaveshapingEngine::Reset() {
  
}

inline float Tame(float f0, float harmonics, float order) {
  f0 *= harmonics;
  float max_f = 0.5f / order;
  float max_amount = 1.0f - (f0 - max_f) / (0.5f - max_f);
  CONSTRAIN(max_amount, 0.0f, 1.0f);
  return max_amount * max_amount * max_amount;
}

inline void WaveshapingEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  const float root = parameters.note;
  
  const float f0 = NoteToFrequency(root);
  const float pw = parameters.morph * 0.45f + 0.5f;
  
  // Start from bandlimited slope signal.
  const uint32_t hard_sync = LEGION_HARD_SYNC_EVENTS(parameters);
  slope_.RenderLinearFm<OSCILLATOR_SHAPE_SLOPE>(
      f0, pw, parameters.frequency_offset, out, size, hard_sync);
  triangle_.RenderLinearFm<OSCILLATOR_SHAPE_SLOPE>(
      f0, 0.5f, parameters.frequency_offset, aux, size, hard_sync);

  // Try to estimate how rich the spectrum is, and reduce the range of the
  // waveshaping control accordingly.
  const float slope = 3.0f + fabsf(parameters.morph - 0.5f) * 5.0f;
  const float shape_amount = fabsf(parameters.harmonics - 0.5f) * 2.0f;
  const float shape_amount_attenuation = Tame(f0, slope, 16.0f);
  const float wavefolder_gain = parameters.timbre;
  const float wavefolder_gain_attenuation = Tame(
      f0,
      slope * (3.0f + shape_amount * shape_amount_attenuation * 5.0f),
      12.0f);
  
  // Apply waveshaper / wavefolder.
  ParameterInterpolator shape_modulation(
      &previous_shape_,
      0.5f + (parameters.harmonics - 0.5f) * shape_amount_attenuation,
      size);
  ParameterInterpolator wf_gain_modulation(
      &previous_wavefolder_gain_,
      0.03f + 0.46f * wavefolder_gain * wavefolder_gain_attenuation,
      size);
  const float overtone_gain = parameters.timbre * (2.0f - parameters.timbre);
  const float symmetry = ApplyTwist(
      0.0f, -0.22f, 0.22f, parameters.twist);
  ParameterInterpolator overtone_gain_modulation(
      &previous_overtone_gain_,
      overtone_gain * (2.0f - overtone_gain),
      size);

  // In stereo the two wavefolder tables are genuinely different shapings of
  // the same drive index, so they are panned apart instead of blended into a
  // single AUX. fold leans left (0.25), fold_2 leans right (0.75); both tables
  // reach both channels (equal-power), so a mono sum keeps them in phase.
  float fold_left, fold_right, fold_2_left, fold_2_right;
  StereoPanGains(0.25f, &fold_left, &fold_right);
  StereoPanGains(0.75f, &fold_2_left, &fold_2_right);

  for (size_t i = 0; i < size; ++i) {
    float shape = shape_modulation.Next() * 3.9999f;
    MAKE_INTEGRAL_FRACTIONAL(shape);
    
    const int16_t* shape_1 = lookup_table_i16_table[shape_integral];
    const int16_t* shape_2 = lookup_table_i16_table[shape_integral + 1];
    
    float ws_index = 127.0f * out[i] + 128.0f;
    MAKE_INTEGRAL_FRACTIONAL(ws_index)
    ws_index_integral &= 255;
    
    float x0 = static_cast<float>(shape_1[ws_index_integral]) / 32768.0f;
    float x1 = static_cast<float>(shape_1[ws_index_integral + 1]) / 32768.0f;
    float x = x0 + (x1 - x0) * ws_index_fractional;

    float y0 = static_cast<float>(shape_2[ws_index_integral]) / 32768.0f;
    float y1 = static_cast<float>(shape_2[ws_index_integral + 1]) / 32768.0f;
    float y = y0 + (y1 - y0) * ws_index_fractional;
    
    float mix = x + (y - x) * shape_fractional;
    float index = (mix + symmetry) * wf_gain_modulation.Next() + 0.5f;
    CONSTRAIN(index, 0.0f, 1.0f);
    float fold = InterpolateHermite(
        lut_fold + 1, index, 512.0f);
    float fold_2 = -InterpolateHermite(
        lut_fold_2 + 1, index, 512.0f);

    if ((kStereoPair)) {
      out[i] = fold * fold_left + fold_2 * fold_2_left;
      aux[i] = fold * fold_right + fold_2 * fold_2_right;
    } else {
      float sine = Sine(aux[i] * 0.25f + 0.5f);
      out[i] = fold;
      aux[i] = sine + (fold_2 - sine) * overtone_gain_modulation.Next();
    }
  }
}

}  // namespace legion

#undef LEGION_HARD_SYNC_EVENTS
