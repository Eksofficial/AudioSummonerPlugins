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

#include "../util/filter.h"
#include "engine.h"
#include "../oscillator/grainlet_oscillator.h"
#include "../oscillator/vosim_oscillator.h"
#include "../oscillator/z_oscillator.h"
#include "../config.h"
#include <algorithm>

// Windowed sine segments.




namespace legion {
  
class GrainEngine : public Engine {
 public:
  GrainEngine() = default;
  ~GrainEngine() { }
  
  virtual void Init(legion_util::BufferAllocator* allocator);
  virtual void Reset();
  virtual void LoadUserData(const uint8_t* user_data) { }
  virtual void Render(const EngineParameters& parameters,
      float* out,
      float* aux,
      size_t size,
      bool* already_enveloped);
  // OUT/AUX carry L/R when stereo is requested: the two grainlets are
  // DC-blocked separately and panned, and the AUX Z-oscillator is dropped.
  virtual bool stereo_capable() const { return kStereoPair; }

  // Qualified separately from the original catalog's CPU policy.
  virtual bool linear_tzfm_capable() const { return true; }

 private:
  GrainletOscillator grainlet_[2];
  // VOSIMOscillator vosim_oscillator_;
  ZOscillator z_oscillator_;
  legion_util::OnePole dc_blocker_[2];
  
  float grain_balance_;
  
  DISALLOW_COPY_AND_ASSIGN(GrainEngine);
};

}  // namespace legion

// Windowed sine segments.
// OUT = the two grainlets summed and DC-blocked.
// AUX = a separate Z-oscillator.
// In stereo mode OUT/AUX become the left/right channels: the two grainlets are
// DC-blocked separately and panned (grainlet 0 left-of-center, the ratio-
// detuned grainlet 1 right-of-center), and the AUX Z-oscillator is dropped.



#define LEGION_HARD_SYNC_EVENTS(parameters) 0u

namespace legion {

using namespace std;
using namespace legion_util;

inline void GrainEngine::Init(BufferAllocator* allocator) {
  grainlet_[0].Init();
  grainlet_[1].Init();
  // vosim_oscillator_.Init();
  z_oscillator_.Init();
  dc_blocker_[0].Init();
  dc_blocker_[1].Init();
}

inline void GrainEngine::Reset() {
  
}

inline void GrainEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  const float root = parameters.note;
  const float f0 = NoteToFrequency(root);
  
  const float f1 = NoteToFrequency(24.0f + 84.0f * parameters.timbre);
  const float ratio = SemitonesToRatio(-24.0f + 48.0f * parameters.harmonics);
  const float stock_carrier_bleed = parameters.harmonics < 0.5f
      ? 1.0f - 2.0f * parameters.harmonics
      : 0.0f;
  const float carrier_bleed = ApplyTwist(
      stock_carrier_bleed,
      -max(0.0f, 1.0f - 2.0f * stock_carrier_bleed),
      1.0f,
      parameters.twist);
  const float carrier_bleed_fixed = carrier_bleed * (2.0f - fabsf(carrier_bleed));
  const float carrier_shape = 0.33f + (parameters.morph - 0.33f) * \
      max(1.0f - f0 * 24.0f, 0.0f);
  
  const uint32_t hard_sync = LEGION_HARD_SYNC_EVENTS(parameters);
  const float* frequency_offset = parameters.frequency_offset;
  grainlet_[0].Render(
      f0, f1, carrier_shape, carrier_bleed_fixed, out, size, hard_sync,
      frequency_offset);
  grainlet_[1].Render(
      f0,
      f1 * ratio,
      carrier_shape,
      carrier_bleed_fixed,
      aux,
      size,
      hard_sync,
      frequency_offset);
  dc_blocker_[0].set_f<FREQUENCY_DIRTY>(0.3f * f0);

  if ((kStereoPair)) {
    // OUT/AUX become L/R: keep the two grainlets separate, DC-block each on
    // its own blocker (same 0.3*f0 cutoff), then pan. grainlet_[1] carries the
    // HARMONICS ratio detuning, so it belongs off-center. The AUX z-oscillator
    // is not rendered in stereo.
    dc_blocker_[1].set_f<FREQUENCY_DIRTY>(0.3f * f0);
    dc_blocker_[0].Process<FILTER_MODE_HIGH_PASS>(out, size);
    dc_blocker_[1].Process<FILTER_MODE_HIGH_PASS>(aux, size);
    float grainlet_0_left, grainlet_0_right;
    float grainlet_1_left, grainlet_1_right;
    StereoPanGains(0.2f, &grainlet_0_left, &grainlet_0_right);
    StereoPanGains(0.8f, &grainlet_1_left, &grainlet_1_right);
    for (size_t i = 0; i < size; ++i) {
      const float grainlet_0 = out[i];
      const float grainlet_1 = aux[i];
      out[i] = grainlet_0 * grainlet_0_left + grainlet_1 * grainlet_1_left;
      aux[i] = grainlet_0 * grainlet_0_right + grainlet_1 * grainlet_1_right;
    }
    return;
  }

  for (size_t i = 0; i < size; ++i) {
    out[i] = dc_blocker_[0].Process<FILTER_MODE_HIGH_PASS>(out[i] + aux[i]);
  }

  const float cutoff = NoteToFrequency(root + 96.0f * parameters.timbre);
  z_oscillator_.Render(
      f0,
      cutoff,
      parameters.morph,
      parameters.harmonics,
      aux,
      size,
      hard_sync,
      frequency_offset);
  
  dc_blocker_[1].set_f<FREQUENCY_DIRTY>(0.3f * f0);
  dc_blocker_[1].Process<FILTER_MODE_HIGH_PASS>(aux, size);
}

}  // namespace legion

#undef LEGION_HARD_SYNC_EVENTS
