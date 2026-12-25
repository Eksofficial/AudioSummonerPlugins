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
//
// -----------------------------------------------------------------------------
//
// The low-pass gate: its envelope (from plaits/dsp/envelope.h, Copyright 2016 Emilie Gillet) and the gate itself
// (from plaits/dsp/fx/low_pass_gate.h, Copyright 2014 Emilie Gillet), read at eccf089.
// Cabal: joined into one header, the other envelopes and the fixed-point output paths left out, members start as Init() leaves them.

#pragma once

#include "util/parameter_interpolator.h"

namespace legion {

class LPGEnvelope {
 public:
  inline void Init() {
    vactrol_state_ = 0.0f;
    gain_ = 1.0f;
    frequency_ = 0.5f;
    hf_bleed_ = 0.0f;
    ramp_up_ = false;
  }

  inline void Trigger() {
    ramp_up_ = true;
  }

  inline void ProcessPing(
      float attack,
      float peak,
      float short_decay,
      float decay_tail,
      float hf) {
    if (ramp_up_) {
      vactrol_state_ += attack;
      if (vactrol_state_ >= peak) {
        vactrol_state_ = peak;
        ramp_up_ = false;
      }
    }
    ProcessLP(ramp_up_ ? vactrol_state_ : 0.0f, short_decay, decay_tail, hf);
  }

  inline void ProcessLP(
      float level,
      float short_decay,
      float decay_tail,
      float hf) {
    float vactrol_input = level;
    float vactrol_error = (vactrol_input - vactrol_state_);
    float vactrol_state_2 = vactrol_state_ * vactrol_state_;
    float vactrol_state_4 = vactrol_state_2 * vactrol_state_2;
    float tail = 1.0f - vactrol_state_;
    float tail_2 = tail * tail;
    float vactrol_coefficient = (vactrol_error > 0.0f)
        ? 0.6f
        : short_decay + (1.0f - vactrol_state_4) * decay_tail;
    vactrol_state_ += vactrol_coefficient * vactrol_error;
    if (vactrol_state_ < 1e-6f && vactrol_input <= 0.0f) vactrol_state_ = 0.0f;  // Cabal: no denormals

    gain_ = vactrol_state_;
    frequency_ = 0.003f + 0.3f * vactrol_state_4 + hf * 0.04f;
    hf_bleed_ = (tail_2 + (1.0f - tail_2) * hf) * hf * hf;
  }

  inline float gain() const { return gain_; }
  inline float frequency() const { return frequency_; }
  inline float hf_bleed() const { return hf_bleed_; }

 private:
  float vactrol_state_ = 0.0f;
  float gain_ = 0.0f;
  float frequency_ = 0.003f;
  float hf_bleed_ = 0.0f;
  bool ramp_up_ = false;
};

class LowPassGate {
 public:
  void Init() {
    previous_gain_ = 0.0f;
    state_1_ = state_2_ = 0.0f;
  }

  // Cabal: the filter is stmlib::Svf set up as set_f_q<FREQUENCY_DIRTY>(frequency, 0.4f) and run as low-pass, written out here
  // because the ported Svf cannot be copied and a note's memory is cleared by copying.
  void Process(float gain, float frequency, float hf_bleed, float* in_out, size_t size) {
    legion_util::ParameterInterpolator gain_modulation(&previous_gain_, gain, size);
    const float pi = 3.14159265f;
    const float g = frequency * (pi + 3.736e-01f * pi * pi * pi * frequency * frequency);
    const float r = 1.0f / 0.4f;
    const float h = 1.0f / (1.0f + r * g + g * g);
    float state_1 = state_1_, state_2 = state_2_;
    while (size--) {
      const float s = *in_out * gain_modulation.Next();
      const float hp = (s - r * state_1 - g * state_1 - state_2) * h;
      const float bp = g * hp + state_1;
      state_1 = g * hp + bp;
      const float lp = g * bp + state_2;
      state_2 = g * bp + lp;
      *in_out++ = lp + (s - lp) * hf_bleed;
    }
    // Cabal: no denormals in the tail
    state_1_ = (state_1 < 1e-15f && state_1 > -1e-15f) ? 0.0f : state_1;
    state_2_ = (state_2 < 1e-15f && state_2 > -1e-15f) ? 0.0f : state_2;
  }

 private:
  float previous_gain_ = 0.0f;
  float state_1_ = 0.0f;
  float state_2_ = 0.0f;
};

}  // namespace legion
