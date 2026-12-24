#pragma once

// Copyright 2026 Rubato Audio.
// SPDX-License-Identifier: MIT
// Changed for Conclave: joined into one header, conditions resolved, brand names in comments removed.

#include "util/filter.h"
#include <stddef.h>

// legion_util::Svf's state-variable filter, with the same arithmetic, as a plain
// copyable struct.
// legion_util::Svf cannot be copied, and a per-sample loop that writes floats
// through a pointer makes the compiler reload and store a member filter's
// coefficients and state on every sample, since the store might alias them.
// On the module that cost real time in several engines. Copying this struct
// into a local for the loop (and back afterwards) lets them live in
// registers; ProcessBuffer does that itself.




namespace legion {

struct CopyableSvf {
  // legion_util::Svf::Init().
  inline void Init() {
    set_f_q<legion_util::FREQUENCY_DIRTY>(0.01f, 100.0f);
    Reset();
  }

  inline void Reset() {
    state_1 = state_2 = 0.0f;
  }

  template<legion_util::FrequencyApproximation approximation>
  inline void set_f_q(float f, float resonance) {
    g = legion_util::OnePole::tan<approximation>(f);
    r = 1.0f / resonance;
    h = 1.0f / (1.0f + r * g + g * g);
  }

  // set_f_q, given 1 / resonance.
  template<legion_util::FrequencyApproximation approximation>
  inline void set_f_r(float f, float reciprocal_resonance) {
    g = legion_util::OnePole::tan<approximation>(f);
    r = reciprocal_resonance;
    h = 1.0f / (1.0f + r * g + g * g);
  }

  // legion_util::Svf::Process<mode>(float).
  template<legion_util::FilterMode mode>
  inline float Process(float in) {
    const float hp = (in - r * state_1 - g * state_1 - state_2) * h;
    const float bp = g * hp + state_1;
    state_1 = g * hp + bp;
    const float lp = g * bp + state_2;
    state_2 = g * bp + lp;
    if (mode == legion_util::FILTER_MODE_LOW_PASS) {
      return lp;
    } else if (mode == legion_util::FILTER_MODE_BAND_PASS) {
      return bp;
    } else if (mode == legion_util::FILTER_MODE_BAND_PASS_NORMALIZED) {
      return bp * r;
    } else {
      return hp;
    }
  }

  // legion_util::Svf::Process<mode>(in, out, size), on a local copy.
  template<legion_util::FilterMode mode>
  inline void ProcessBuffer(const float* in, float* out, size_t size) {
    CopyableSvf f = *this;
    while (size--) {
      *out++ = f.Process<mode>(*in++);
    }
    *this = f;
  }

  float g;
  float r;
  float h;
  float state_1;
  float state_2;
};

}  // namespace legion
