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
#include "../util/buffer_allocator.h"
#include "../copyable_svf.h"
#include "string.h"
#include "../util/units.h"
#include "../util/random.h"
#include "../noise/dust.h"
#include <algorithm>

// Extended Karplus-Strong, with all the niceties from Rings.




namespace legion {

class StringVoice {
 public:
  StringVoice() = default;
  ~StringVoice() { }
  
  void Init(legion_util::BufferAllocator* allocator);
  void Reset();
  void Render(
      bool sustain,
      bool trigger,
      float accent,
      float f0,
      float structure,
      float brightness,
      float damping,
      float exciter_size,
      float* temp,
      float* out,
      size_t size);
  
 public:
  const float* excite = nullptr;

 private:
  CopyableSvf excitation_filter_;  // see copyable_svf.h
  String string_;
  size_t remaining_noise_samples_;
  
  DISALLOW_COPY_AND_ASSIGN(StringVoice);
};

}  // namespace legion

// Extended Karplus-Strong, with all the niceties from Rings.





namespace legion {

using namespace std;
using namespace legion_util;

inline void StringVoice::Init(BufferAllocator* allocator) {
  excitation_filter_.Init();
  string_.Init(allocator);
  remaining_noise_samples_ = 0;
}

inline void StringVoice::Reset() {
  string_.Reset();
}

inline void StringVoice::Render(
    bool sustain,
    bool trigger,
    float accent,
    float f0,
    float structure,
    float brightness,
    float damping,
    float exciter_size,
    float* temp,
    float* out,
    size_t size) {
  const float density = brightness * brightness;

  brightness += 0.25f * accent * (1.0f - brightness);
  damping += 0.25f * accent * (1.0f - damping);
  
  // Synthesize excitation signal.
  if (trigger || sustain) {
    const float range = 72.0f;
    const float f = 4.0f * f0;
    const float cutoff = min(
        f * SemitonesToRatio((brightness * (2.0f - brightness) - 0.5f) * range),
        0.499f);
    const float q = sustain ? 1.0f : 0.5f;
    // Continuous excitation must not queue a pluck for when sustain ends.
    // Only a trigger in plucked mode starts a finite burst; entering sustain
    // also discards any burst left over from the preceding plucked note.
    remaining_noise_samples_ = sustain
        ? 0 : static_cast<size_t>(exciter_size / f0);
    excitation_filter_.set_f_q<FREQUENCY_DIRTY>(cutoff, q);
  }

  bool silent = false;
  if (sustain) {
    const float dust_f = 0.00005f + 0.99995f * density * density;
    for (size_t i = 0; i < size; ++i) {
      temp[i] = Dust(dust_f) * (8.0f - dust_f * 6.0f) * accent;
    }
  } else if (remaining_noise_samples_) {
    size_t noise_samples = min(remaining_noise_samples_, size);
    remaining_noise_samples_ -= noise_samples;
    size_t tail = size - noise_samples;
    float* start = temp;
    while (noise_samples--) {
      *start++ = 2.0f * Random::GetFloat() - 1.0f;
    }
    while (tail--) {
      *start++ = 0.0f;
    }
  } else {
    fill(&temp[0], &temp[size], 0.0f);
    silent = true;
  }

  // Fed silence with both states zero, the filter outputs +0 and leaves +0 in
  // both states, whatever the signs of the zeros it held: skip the arithmetic.
  // Two of the three strings are never excited while the trigger is
  // unpatched, so this is most of the excitation filtering there.
  if (silent &&
      excitation_filter_.state_1 == 0.0f &&
      excitation_filter_.state_2 == 0.0f) {
    excitation_filter_.Reset();
  } else {
    excitation_filter_.ProcessBuffer<FILTER_MODE_LOW_PASS>(temp, temp, size);
  }
  float non_linearity = structure < 0.24f
      ? (structure - 0.24f) * 4.166f
      : (structure > 0.26f ? (structure - 0.26f) * 1.35135f : 0.0f);
  if (excite) for (size_t i = 0; i < size; ++i) temp[i] += excite[i];    // Conclave
  string_.Process(f0, non_linearity, brightness, damping, temp, out, size);
}

}  // namespace legion
