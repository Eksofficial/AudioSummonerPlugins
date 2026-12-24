#pragma once

// Copyright 2012 Emilie Gillet.
// Copyright 2026 Lyle Mills.
// SPDX-License-Identifier: MIT
// Changed for Conclave: joined into one header, conditions resolved, brand names in comments removed.

#include "../engine/engine.h"
#include "../config.h"
#include "../util/dsp.h"
#include "../util/parameter_interpolator.h"
#include "../downsampler/4x_downsampler.h"
#include <algorithm>




namespace legion {

// the original decimation_count spans 1..512 at its 384 kHz internal rate. Halved
// here for the port's 192 kHz internal rate, so both bottom out at 750 Hz.
const float kToyMaxDecimation = 256.0f;

// The right channel's hold clock runs slightly fast so the two sides drift
// against each other. At MORPH 1 -- where the point is that the crush LOCKS
// to the note -- this deliberately unlocks one side; the width is worth it
// and mono users are unaffected.
const float kToyStereoClockRatio = 1.0293f;

class ToyEngine : public Engine {
 public:
  ToyEngine() = default;
  ~ToyEngine() { }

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
  float phase_;
  float ramp_increment_;

  float decimation_counter_;
  uint8_t held_sample_;

  float decimation_counter_r_;
  uint8_t held_sample_r_;

  float downsampler_state_;
  float downsampler_state_r_;

  float dc_input_;
  float dc_output_;
  float dc_input_aux_;
  float dc_output_aux_;

  DISALLOW_COPY_AND_ASSIGN(ToyEngine);
};

}  // namespace legion

// the original TOY* model: a bit-mangled phase ramp through a sample-and-hold
// clock, 4x oversampled and decimated.





namespace legion {

using namespace std;
using namespace legion_util;

namespace {

// the original mangler, kept in uint8 arithmetic because the wrap is the sound:
//   held = (((phase >> 24) ^ (x << 1)) & (~x)) + (x >> 1)
// `~x` masks off every bit the operand sets.
// TWIST then folds the mangled byte: `gain` (8.8) stretches it about `centre`
// and whatever leaves the byte reflects back in. Unity is the original, bit for bit.
inline uint8_t MangleRamp(uint8_t ramp, uint8_t x, int gain, int centre) {
  const int masked = (ramp ^ (x << 1)) & (~static_cast<int>(x));
  const int value = static_cast<uint8_t>(masked + (x >> 1));
  if (gain == 256) {
    return static_cast<uint8_t>(value);
  }
  int driven = (((value - centre) * gain >> 8) + centre) & 511;
  if (driven > 255) {
    driven = 511 - driven;
  }
  return static_cast<uint8_t>(driven);
}

}  // namespace

inline void ToyEngine::Init(BufferAllocator* allocator) {
  (void) allocator;
  Reset();
}

inline void ToyEngine::Reset() {
  phase_ = 0.0f;
  ramp_increment_ = 0.0f;
  decimation_counter_ = 0.0f;
  held_sample_ = 128;
  decimation_counter_r_ = 0.0f;
  held_sample_r_ = 128;
  downsampler_state_ = 0.0f;
  downsampler_state_r_ = 0.0f;
  dc_input_ = 0.0f;
  dc_output_ = 0.0f;
  dc_input_aux_ = 0.0f;
  dc_output_aux_ = 0.0f;
}

inline void ToyEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  *already_enveloped = false;

  if (parameters.trigger & TRIGGER_RISING_EDGE) {
    phase_ = 0.0f;
    decimation_counter_ = 0.0f;
    decimation_counter_r_ = 0.0f;
  }

  // 4x oversampling: the ramp advances a quarter turn per sub-sample.
  const float target_increment = NoteToFrequency(parameters.note) * 0.25f;

  // HARMONICS is the original `x = parameter_[1] >> 8`, the mangle operand.
  const uint8_t x = static_cast<uint8_t>(parameters.harmonics * 127.0f);

  // TWIST drives the folder harder away from noon: about the middle of the
  // byte counter-clockwise, about its lower quarter clockwise.
  const float drive = fabsf(2.0f * parameters.twist - 1.0f);
  const bool even = parameters.twist < 0.5f;
  const int centre = even ? 128 : 64;
  const int gain = 256 + static_cast<int>((even ? 480.0f : 360.0f) * drive);

  // TIMBRE sets the free-running hold count, the original pitch-independent clock.
  float free_count = kToyMaxDecimation - \
      (kToyMaxDecimation - 1.0f) * parameters.timbre;

  // MORPH crossfades that clock toward one that TRACKS the played note, so
  // the crush artefacts lock to the pitch instead of beating against it. The
  // ratio form makes the two coincide exactly at MIDI 60, so the knob does
  // not jump during a middle-C audition.
  const float note_frequency = max(1e-6f, NoteToFrequency(parameters.note));
  const float tracked_count = free_count * \
      NoteToFrequency(60.0f) / note_frequency;
  float count = free_count + \
      (tracked_count - free_count) * parameters.morph;
  CONSTRAIN(count, 1.0f, 4096.0f);
  const float count_r = count / kToyStereoClockRatio;

  ParameterInterpolator increment_modulation(
      &ramp_increment_, target_increment, size);

  Downsampler downsampler(&downsampler_state_);
  Downsampler downsampler_r(&downsampler_state_r_);

  for (size_t i = 0; i < size; ++i) {
    float increment = increment_modulation.Next();
    if (parameters.frequency_offset) {
      increment += parameters.frequency_offset[i] * 0.25f;
      CONSTRAIN(increment, -0.125f, 0.124999f);
    }
    float raw = 0.0f;

    for (int t = 0; t < 4; ++t) {
      phase_ += increment;
      if (phase_ >= 1.0f) {
        phase_ -= 1.0f;
      } else if (phase_ < 0.0f) {
        phase_ += 1.0f;
      }
      const uint8_t ramp = static_cast<uint8_t>(phase_ * 256.0f);

      decimation_counter_ += 1.0f;
      if (decimation_counter_ >= count) {
        held_sample_ = MangleRamp(ramp, x, gain, centre);
        decimation_counter_ = 0.0f;
      }
      const float sample = \
          (static_cast<float>(held_sample_) - 128.0f) * (1.0f / 128.0f);
      downsampler.Accumulate(t, sample);
      raw = sample;

      if (kStereoPair) {
        decimation_counter_r_ += 1.0f;
        if (decimation_counter_r_ >= count_r) {
          held_sample_r_ = MangleRamp(ramp, x, gain, centre);
          decimation_counter_r_ = 0.0f;
        }
        downsampler_r.Accumulate(t, \
            (static_cast<float>(held_sample_r_) - 128.0f) * (1.0f / 128.0f));
      }
    }

    const float filtered = downsampler.Read();
    const float dc_out = filtered - dc_input_ + 0.9975f * dc_output_;
    dc_input_ = filtered;
    dc_output_ = dc_out;
    out[i] = dc_out;

    if (kStereoPair) {
      const float filtered_r = downsampler_r.Read();
      const float dc_r = filtered_r - dc_input_aux_ + 0.9975f * dc_output_aux_;
      dc_input_aux_ = filtered_r;
      dc_output_aux_ = dc_r;
      aux[i] = dc_r;
    } else {
      // The last sub-sample with no reconstruction filter: the same mangler
      // heard through its own aliasing, which is the lo-fi half of the model.
      const float dc_aux = raw - dc_input_aux_ + 0.9975f * dc_output_aux_;
      dc_input_aux_ = raw;
      dc_output_aux_ = dc_aux;
      aux[i] = dc_aux;
    }
  }
}

}  // namespace legion
