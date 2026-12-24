#pragma once

// Copyright 2026 Lyle Mills.
// SPDX-License-Identifier: MIT
// Changed for Conclave: joined into one header, conditions resolved, brand names in comments removed.

#include "../engine/engine.h"
#include "../config.h"
#include "../oscillator/sine_oscillator.h"
#include "../util/units.h"
#include "../util/random.h"
#include <algorithm>

// Glisson/granular chirp synthesis engine.
// OUT: grains gliding along their pitch trajectory. AUX: the same grains
// with the glide reversed. In stereo mode, OUT/AUX become left/right: each
// grain picks a random pan trajectory whose endpoints mirror across the
// center, so grains sweep the stereo field the way they sweep pitch.



namespace legion {

// Five grains keep the densest setting inside a safer real-time CPU budget on
// the STM32F3 while still producing a continuous cloud.
const int kNumGlissonGrains = 5;

class GlissonEngine : public Engine {
 public:
  GlissonEngine() = default;
  ~GlissonEngine() { }

  virtual void Init(legion_util::BufferAllocator* allocator);
  virtual void Reset();
  virtual void LoadUserData(const uint8_t* user_data) { }
  virtual void Render(const EngineParameters& parameters,
      float* out,
      float* aux,
      size_t size,
      bool* already_enveloped);
  virtual bool stereo_capable() const { return kStereoPair; }

  // Qualified separately from the original catalog's CPU policy.
  virtual bool linear_tzfm_capable() const { return true; }

 private:
  struct Grain {
    float phase;
    float aux_phase;
    float envelope_phase;
    float envelope_increment;
    float start_ratio;
    float end_ratio;
    float start_gain_left;
    float start_gain_right;
    float end_gain_left;
    float end_gain_right;
  };

  void StartGrain(
      Grain* grain,
      float scatter,
      float direction,
      float duration,
      float delay,
      bool stereo);

  template<bool render_aux>
  void RenderMono(
      const EngineParameters& parameters,
      int num_grains,
      float f0,
      float scatter,
      float direction,
      float duration,
      float gain,
      float last_gain,
      float* out,
      float* aux,
      size_t size);

  Grain grain_[kNumGlissonGrains];
  int num_grains_;
  bool reset_pending_;

  DISALLOW_COPY_AND_ASSIGN(GlissonEngine);
};

}  // namespace legion

// Glisson/granular chirp synthesis engine.




namespace legion {

using namespace std;
using namespace legion_util;

namespace {

// Keep chirps below the least useful top octave. This intentionally uses a
// cheap clamp: the engine calls it twice per grain per sample on a 72 MHz MCU.
inline float LimitFrequency(float frequency) {
  return min(0.22f, frequency);
}

}  // namespace

inline void GlissonEngine::Init(BufferAllocator* allocator) {
  Reset();
}

inline void GlissonEngine::Reset() {
  for (int i = 0; i < kNumGlissonGrains; ++i) {
    grain_[i].phase = 0.0f;
    grain_[i].aux_phase = 0.0f;
    grain_[i].envelope_phase = 1.0f;
    grain_[i].envelope_increment = 0.001f;
    grain_[i].start_ratio = 1.0f;
    grain_[i].end_ratio = 1.0f;
    StereoPanGains(
        0.5f, &grain_[i].start_gain_left, &grain_[i].start_gain_right);
    grain_[i].end_gain_left = grain_[i].start_gain_left;
    grain_[i].end_gain_right = grain_[i].start_gain_right;
  }
  num_grains_ = 0;
  reset_pending_ = true;
}

// Once a grain, so it is built for size.
inline void GlissonEngine::StartGrain(
    Grain* grain,
    float scatter,
    float direction,
    float duration,
    float delay,
    bool stereo) {
  const float random_pitch = 2.0f * Random::GetFloat() - 1.0f;
  const float centre = random_pitch * scatter;
  const float excursion = direction * (3.0f + 0.65f * scatter);

  grain->start_ratio = SemitonesToRatio(centre - 0.5f * excursion);
  grain->end_ratio = SemitonesToRatio(centre + 0.5f * excursion);
  grain->envelope_phase = -delay;
  grain->envelope_increment = 1.0f / duration;

  // Drawn only in stereo, so that the mono render consumes an unchanged
  // random sequence.
  if (stereo) {
    // Independent, arcsine-distributed endpoints: uniform draws average too
    // close to the centre to read as wide, and a mirrored trajectory would
    // cross the centre exactly when the parabolic grain envelope peaks.
    const float start_pan = 0.5f - \
        0.5f * Sine(0.25f + 0.5f * Random::GetFloat());
    const float end_pan = 0.5f - \
        0.5f * Sine(0.25f + 0.5f * Random::GetFloat());
    StereoPanGains(
        start_pan, &grain->start_gain_left, &grain->start_gain_right);
    StereoPanGains(
        end_pan, &grain->end_gain_left, &grain->end_gain_right);
  }
}

// The mono render. Each grain runs on a local copy, written back after its
// samples: as a member reached through `g`, every store to `out`/`aux` could
// alias its phases, so they were reloaded and stored every sample. When the
// voice discards AUX (render_aux false) the reverse-chirp oscillator that
// only feeds AUX is skipped; its phase pauses, which nothing can hear.
template<bool render_aux>
inline void GlissonEngine::RenderMono(
    const EngineParameters& parameters,
    int num_grains,
    float f0,
    float scatter,
    float direction,
    float duration,
    float gain,
    float last_gain,
    float* out,
    float* aux,
    size_t size) {
  const float twist = parameters.twist;
  for (int i = 0; i < num_grains; ++i) {
    if (i == num_grains - 1) {
      gain = last_gain;
    }
    Grain grain = grain_[i];
    Grain* g = &grain;
    for (size_t j = 0; j < size; ++j) {
      g->envelope_phase += g->envelope_increment;
      if (g->envelope_phase >= 1.0f) {
        StartGrain(g, scatter, direction, duration, 0.0f, false);
      }
      if (g->envelope_phase < 0.0f) {
        continue;
      }

      float t = g->envelope_phase;
      // The fourth macro also bends the trajectory: short grains are nearly
      // linear, long grains linger at their endpoints.
      const float curved = t * t * (3.0f - 2.0f * t);
      t += (curved - t) * twist;
      const float ratio = g->start_ratio + \
          (g->end_ratio - g->start_ratio) * t;
      const float reverse_ratio = render_aux ? g->end_ratio + \
          (g->start_ratio - g->end_ratio) * t : 0.0f;

      float fundamental = f0;
      if (parameters.frequency_offset) {
        fundamental += parameters.frequency_offset[j];
        fundamental = LEGION_BUILD_EXTENDED_TZFM ? TzfmLimit(fundamental, 0.49f) : max(0.0f, fundamental);
      }
      g->phase += (LEGION_BUILD_EXTENDED_TZFM && fundamental < 0.0f
          ? -LimitFrequency(-fundamental * ratio) : LimitFrequency(fundamental * ratio));
      g->phase = TzfmWrap(g->phase);
      if (render_aux) {
        g->aux_phase += LEGION_BUILD_EXTENDED_TZFM
            ? TzfmLimit(fundamental * reverse_ratio, 0.22f)
            : LimitFrequency(fundamental * reverse_ratio);
        g->aux_phase = TzfmWrap(g->aux_phase);
      }

      // A parabolic grain window avoids a third interpolated sine lookup
      // for every grain and sample. The remaining oscillator phases are
      // already wrapped, so the cheaper no-wrap lookup is safe.
      const float envelope = 4.0f * g->envelope_phase * \
          (1.0f - g->envelope_phase);
      out[j] += SineNoWrap(g->phase) * envelope * gain;
      if (render_aux) {
        aux[j] += SineNoWrap(g->aux_phase) * envelope * gain;
      }
    }
    grain_[i] = grain;
  }
}

inline void GlissonEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  fill(&out[0], &out[size], 0.0f);
  fill(&aux[0], &aux[size], 0.0f);

  const float f0 = NoteToFrequency(parameters.note);
  const float scatter = 2.0f + 34.0f * parameters.harmonics * \
      parameters.harmonics;
  const float direction = 2.0f * parameters.morph - 1.0f;
  const float duration_seconds = 0.012f * SemitonesToRatio(
      parameters.twist * 60.0f);
  const float duration = duration_seconds * kCorrectedSampleRate;
  // The last grain fades in with the knob instead of switching on.
  const float density = 1.0f + \
      parameters.timbre * static_cast<float>(kNumGlissonGrains - 1);
  const int num_grains = static_cast<int>(density + 0.999f);

  if (reset_pending_ || (parameters.trigger & TRIGGER_RISING_EDGE)) {
    for (int i = 0; i < kNumGlissonGrains; ++i) {
      StartGrain(
          &grain_[i],
          scatter,
          direction,
          duration,
          static_cast<float>(i) / static_cast<float>(num_grains),
          (kStereoPair));
    }
    reset_pending_ = false;
  } else if (num_grains > num_grains_) {
    for (int i = num_grains_; i < num_grains; ++i) {
      StartGrain(
          &grain_[i], scatter, direction, duration, 0.0f, (kStereoPair));
    }
  }
  num_grains_ = num_grains;

  const float gain = 0.72f / density;
  const float last_gain = \
      gain * (density - static_cast<float>(num_grains - 1));
  if ((kStereoPair)) {
    for (int i = 0; i < num_grains; ++i) {
      Grain* g = &grain_[i];
      const float grain_gain = i == num_grains - 1 ? last_gain : gain;
      for (size_t j = 0; j < size; ++j) {
        g->envelope_phase += g->envelope_increment;
        if (g->envelope_phase >= 1.0f) {
          StartGrain(g, scatter, direction, duration, 0.0f, true);
        }
        if (g->envelope_phase < 0.0f) {
          continue;
        }

        float t = g->envelope_phase;
        const float curved = t * t * (3.0f - 2.0f * t);
        t += (curved - t) * parameters.twist;
        const float ratio = g->start_ratio + \
            (g->end_ratio - g->start_ratio) * t;

        float fundamental = f0;
        if (parameters.frequency_offset) {
          fundamental += parameters.frequency_offset[j];
          fundamental = LEGION_BUILD_EXTENDED_TZFM ? TzfmLimit(fundamental, 0.49f) : max(0.0f, fundamental);
        }
        g->phase += (LEGION_BUILD_EXTENDED_TZFM && fundamental < 0.0f
            ? -LimitFrequency(-fundamental * ratio) : LimitFrequency(fundamental * ratio));
        g->phase = TzfmWrap(g->phase);

        const float envelope = 4.0f * g->envelope_phase * \
            (1.0f - g->envelope_phase);
        const float sample = SineNoWrap(g->phase) * envelope * grain_gain;
        // Only the forward chirp is rendered, panned along its trajectory
        // with the same bent t as the pitch glide.
        out[j] += sample * (g->start_gain_left + \
            (g->end_gain_left - g->start_gain_left) * t);
        aux[j] += sample * (g->start_gain_right + \
            (g->end_gain_right - g->start_gain_right) * t);
      }
    }
  } else if (parameters.aux_discarded) {
    RenderMono<false>(parameters, num_grains, f0, scatter, direction,
        duration, gain, last_gain, out, aux, size);
  } else {
    RenderMono<true>(parameters, num_grains, f0, scatter, direction,
        duration, gain, last_gain, out, aux, size);
  }
}

}  // namespace legion
