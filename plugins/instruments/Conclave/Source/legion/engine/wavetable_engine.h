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
#include "../oscillator/sine_oscillator.h"
#include "../oscillator/wavetable_oscillator.h"
#include "../config.h"
#include "../integrated_wavetable.h"
#include "../resources.h"
#include <cmath>
#include <algorithm>

// 8x8x3 wave terrain.
// OUT: an 8-point (x, y, z) interpolation of the 3-D wavetable at the wave
// phase, differentiated and gain-scaled. AUX: a 5-bit bitcrush of OUT. In
// stereo mode, OUT/AUX become L/R: the wavetable is evaluated once and the
// right channel is a short all-pass phase rotation of the left. This preserves
// the interpolated spectrum without doubling the 8-wave Hermite read.




namespace legion {


class WavetableEngine : public Engine {
 public:
  WavetableEngine() = default;
  ~WavetableEngine() { }
  
  virtual void Init(legion_util::BufferAllocator* allocator);
  virtual void Reset();
  virtual void LoadUserData(const uint8_t* user_data);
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

  float ReadCell(
      int x0, int x1, int y0, int y1, int z0, int z1,
      float x_fractional, float y_fractional, float z_fractional,
      int phase_integral, float phase_fractional);
   
  float phase_;
  
  float x_pre_lp_;
  float y_pre_lp_;
  float z_pre_lp_;
  
  float x_lp_;
  float y_lp_;
  float z_lp_;

  float previous_x_;
  float previous_y_;
  float previous_z_;
  float previous_f0_;
  
  // Maps a (bank, X, Y) coordinate to a waveform index.
  // This allows all waveforms to be reshuffled by the user to create new maps.
  const int16_t** wave_map_;
  
  Differentiator diff_out_;
  StereoPhaseAllpass<7> stereo_allpass_;

  DISALLOW_COPY_AND_ASSIGN(WavetableEngine);
};

}  // namespace legion

// 8x8x3 wave terrain.




#ifndef LEGION_WAVETABLE_PRODUCTION_AUTOSWEEP
#define LEGION_WAVETABLE_PRODUCTION_AUTOSWEEP 0
#endif

namespace legion {

using namespace std;
using namespace legion_util;

const int kNumBanks = 4;
const int kNumWavesPerBank = 64;
const int kNumWaves = 192;
const int kNumCustomWaves = 15;

const size_t kTableSize = 128;
const float kTableSizeF = float(kTableSize);

#if LEGION_WAVETABLE_PRODUCTION_AUTOSWEEP
// Autonomous hardware gate for recipe-defined banks. The ordinary builder
// never defines this flag, so these constants and branches are absent from
// shipping firmware. Four differently pitched windows sweep the full
// HARMONICS path while exercising neutral and corner TIMBRE/MORPH/TWIST
// settings. Silent settling gaps make a Core Audio capture self-synchronizing.
const uint32_t kWavetableAutosweepLeaderSamples = 6u * 48000u;
const uint32_t kWavetableAutosweepGapSamples = 3u * 24000u;
const uint32_t kWavetableAutosweepWindowSamples = 8u * 48000u;
const uint32_t kWavetableAutosweepSlotSamples =
    kWavetableAutosweepGapSamples + kWavetableAutosweepWindowSamples;
const uint32_t kWavetableAutosweepProfiles = 4u;
const uint32_t kWavetableAutosweepTrailerSamples = 6u * 48000u;
const uint32_t kWavetableAutosweepCycleSamples =
    kWavetableAutosweepLeaderSamples +
    kWavetableAutosweepProfiles * kWavetableAutosweepSlotSamples +
    kWavetableAutosweepTrailerSamples;

uint32_t wavetable_autosweep_samples = 0;
#endif

inline void WavetableEngine::Init(BufferAllocator* allocator) {
  phase_ = 0.0f;

  x_lp_ = 0.0f;
  y_lp_ = 0.0f;
  z_lp_ = 0.0f;
  
  x_pre_lp_ = 0.0f;
  y_pre_lp_ = 0.0f;
  z_pre_lp_ = 0.0f;

  previous_x_ = 0.0f;
  previous_y_ = 0.0f;
  previous_z_ = 0.0f;
  previous_f0_ = a0;

  diff_out_.Init();
  stereo_allpass_.Init();

  wave_map_ = allocator->Allocate<const int16_t*>(kNumWavesPerBank);
}

inline void WavetableEngine::Reset() {
  
}

inline void WavetableEngine::LoadUserData(const uint8_t* user_data) {
  for (int bank = 0; bank < kNumBanks; ++bank) {
    for (int wave = 0; wave < kNumWavesPerBank; ++wave) {
      int i = bank * kNumWavesPerBank + wave;

      int w = i;
      if (bank == kNumBanks - 1) {
        w = user_data ? user_data[wave] : (w * 101 % kNumWaves);
      }

      if (w >= kNumWaves) {
        const int16_t* base = (const int16_t*)(user_data + 64);
        w = min(w - kNumWaves, kNumCustomWaves);
        wave_map_[i] = base + size_t(w) * (kTableSize + 4);
      } else {
        const int16_t* wave = FactoryIntegratedWavetable(w);
        // Customized banks never read omitted factory entries through this
        // legacy map. Give the allocator a valid fallback nevertheless.
        wave_map_[i] = wave ? wave : FactoryIntegratedWavetableBank(0);
      }
    }
  }
}


inline float Clamp(float x, float amount) {
  x = x - 0.5f;
  x *= amount;
  CONSTRAIN(x, -0.5f, 0.5f);
  x += 0.5f;
  return x;
}

inline float WavetableEngine::ReadCell(
    int x0, int x1, int y0, int y1, int z0, int z1,
    float x_fractional, float y_fractional, float z_fractional,
    int phase_integral, float phase_fractional) {
  const int16_t* waves[8] = {
    wave_map_[x0 + y0 * 8 + z0 * kNumWavesPerBank],
    wave_map_[x1 + y0 * 8 + z0 * kNumWavesPerBank],
    wave_map_[x0 + y1 * 8 + z0 * kNumWavesPerBank],
    wave_map_[x1 + y1 * 8 + z0 * kNumWavesPerBank],
    wave_map_[x0 + y0 * 8 + z1 * kNumWavesPerBank],
    wave_map_[x1 + y0 * 8 + z1 * kNumWavesPerBank],
    wave_map_[x0 + y1 * 8 + z1 * kNumWavesPerBank],
    wave_map_[x1 + y1 * 8 + z1 * kNumWavesPerBank],
  };
  float phase_samples[4];
  for (int tap = 0; tap < 4; ++tap) {
    const int p = phase_integral + tap;
    const float x00 = waves[0][p] +
        (waves[1][p] - waves[0][p]) * x_fractional;
    const float x10 = waves[2][p] +
        (waves[3][p] - waves[2][p]) * x_fractional;
    const float z0_sample = x00 + (x10 - x00) * y_fractional;
    const float x01 = waves[4][p] +
        (waves[5][p] - waves[4][p]) * x_fractional;
    const float x11 = waves[6][p] +
        (waves[7][p] - waves[6][p]) * x_fractional;
    const float z1_sample = x01 + (x11 - x01) * y_fractional;
    phase_samples[tap] =
        z0_sample + (z1_sample - z0_sample) * z_fractional;
  }
  return InterpolateWaveHermite(phase_samples, 0, phase_fractional);
}

inline void WavetableEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
#if LEGION_WAVETABLE_PRODUCTION_AUTOSWEEP
  EngineParameters automated = parameters;
  uint32_t position = wavetable_autosweep_samples;
  bool silent = true;
  int profile = 0;
  float harmonics = 0.0f;
  if (position >= kWavetableAutosweepLeaderSamples) {
    position -= kWavetableAutosweepLeaderSamples;
    const uint32_t profile_region =
        kWavetableAutosweepProfiles * kWavetableAutosweepSlotSamples;
    if (position < profile_region) {
      profile = static_cast<int>(position / kWavetableAutosweepSlotSamples);
      const uint32_t within_slot = position % kWavetableAutosweepSlotSamples;
      if (within_slot >= kWavetableAutosweepGapSamples) {
        silent = false;
        harmonics = static_cast<float>(
            within_slot - kWavetableAutosweepGapSamples) /
            static_cast<float>(kWavetableAutosweepWindowSamples - 1u);
        CONSTRAIN(harmonics, 0.0f, 1.0f);
      }
    }
  }
  static const float kNotes[kWavetableAutosweepProfiles] = {
    36.0f, 48.0f, 60.0f, 72.0f,
  };
  static const float kTimbres[kWavetableAutosweepProfiles] = {
    0.5f, 0.0f, 1.0f, 1.0f,
  };
  static const float kMorphs[kWavetableAutosweepProfiles] = {
    0.5f, 1.0f, 1.0f, 0.0f,
  };
  static const float kTwists[kWavetableAutosweepProfiles] = {
    0.5f, 0.5f, 0.0f, 1.0f,
  };
  automated.note = kNotes[profile];
  automated.timbre = kTimbres[profile];
  automated.morph = kMorphs[profile];
  automated.twist = kTwists[profile];
  automated.harmonics = harmonics;
  automated.stereo = false;

  wavetable_autosweep_samples += static_cast<uint32_t>(size);
  while (wavetable_autosweep_samples >= kWavetableAutosweepCycleSamples) {
    wavetable_autosweep_samples -= kWavetableAutosweepCycleSamples;
  }
  RenderInternal<false>(automated, out, aux, size, already_enveloped);
  if (silent) {
    fill(out, out + size, 0.0f);
    fill(aux, aux + size, 0.0f);
  }
  return;
#endif
    RenderInternal<false>(parameters, out, aux, size, already_enveloped);
}

template<bool process_hard_sync>
inline void WavetableEngine::RenderInternal(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  uint32_t hard_sync = 0;
  const float f0 = NoteToFrequency(parameters.note);
  
  ONE_POLE(x_pre_lp_, parameters.timbre * 6.9999f, 0.2f);
  ONE_POLE(y_pre_lp_, parameters.morph * 6.9999f, 0.2f);
  ONE_POLE(z_pre_lp_, parameters.harmonics * 6.9999f, 0.05f);
  
  const float x = x_pre_lp_;
  const float y = y_pre_lp_;
  const float z = z_pre_lp_;
  
  const float quantization = min(max(z - 3.0f, 0.0f), 1.0f);
  const float phase_warp = 0.14f * (2.0f * parameters.twist - 1.0f);
  const float lp_coefficient = min(
      max(2.0f * f0 * (4.0f - 3.0f * quantization), 0.01f), 0.1f);
  
  MAKE_INTEGRAL_FRACTIONAL(x);
  MAKE_INTEGRAL_FRACTIONAL(y);
  MAKE_INTEGRAL_FRACTIONAL(z);
  
  x_fractional += quantization * (Clamp(x_fractional, 16.0f) - x_fractional);
  y_fractional += quantization * (Clamp(y_fractional, 16.0f) - y_fractional);
  z_fractional += quantization * (Clamp(z_fractional, 16.0f) - z_fractional);
  
  ParameterInterpolator x_modulation(
      &previous_x_, static_cast<float>(x_integral) + x_fractional, size);
  ParameterInterpolator y_modulation(
      &previous_y_, static_cast<float>(y_integral) + y_fractional, size);
  ParameterInterpolator z_modulation(
      &previous_z_, static_cast<float>(z_integral) + z_fractional, size);

  ParameterInterpolator f0_modulation(&previous_f0_, f0, size);
  const float* frequency_offset = parameters.frequency_offset;
  
  while (size--) {
    float f0 = f0_modulation.Next();
    if (frequency_offset) {
      f0 += *frequency_offset++;
      CONSTRAIN(f0, -0.5f, 0.499999f);
    }
    const float absolute_f0 = max(fabsf(f0), 1.0e-7f);
    const float gain =
        (1.0f / (absolute_f0 * 131072.0f)) * (0.95f - absolute_f0);
    const float cutoff = min(kTableSizeF * absolute_f0, 1.0f);
    
    ONE_POLE(x_lp_, x_modulation.Next(), lp_coefficient);
    ONE_POLE(y_lp_, y_modulation.Next(), lp_coefficient);
    ONE_POLE(z_lp_, z_modulation.Next(), lp_coefficient);
    
    const float x = x_lp_;
    const float y = y_lp_;
    const float z = z_lp_;

    MAKE_INTEGRAL_FRACTIONAL(x);
    MAKE_INTEGRAL_FRACTIONAL(y);
    MAKE_INTEGRAL_FRACTIONAL(z);

    if (process_hard_sync) {
      if (hard_sync & 1) {
        // Reset only the table traversal. Coordinate smoothing,
        // differentiation, and stereo phase rotation remain continuous.
        phase_ = 0.0f;
      }
      hard_sync >>= 1;
    }
    phase_ += f0;
    if (phase_ >= 1.0f) {
      phase_ -= 1.0f;
    } else if (phase_ < 0.0f) {
      phase_ += 1.0f;
    }
    
    const float warped_phase = phase_ + phase_warp * Sine(phase_);
    const float p = warped_phase * kTableSizeF;
    MAKE_INTEGRAL_FRACTIONAL(p);
    
    {
      int x0 = x_integral;
      if (x0 < 0) x0 = 0; else if (x0 > 7) x0 = 7;    // Conclave: the smoothing can step just past the last wave
      int x1 = x0 < 7 ? x0 + 1 : 7;
      int y0 = y_integral;
      if (y0 < 0) y0 = 0; else if (y0 > 7) y0 = 7;
      int y1 = y0 < 7 ? y0 + 1 : 7;
      int z0 = z_integral < 0 ? 0 : z_integral > 7 ? 7 : z_integral;
      int z1 = z0 < 7 ? z0 + 1 : 7;
      
      if (z0 >= 4) {
        z0 = 7 - z0;
      }
      if (z1 >= 4) {
        z1 = 7 - z1;
      }
      
      float mix = ReadCell(
          x0, x1, y0, y1, z0, z1,
          x_fractional, y_fractional, z_fractional,
          p_integral, p_fractional);
      mix = diff_out_.Process(cutoff, mix) * gain;
      *out++ = mix;
      if ((kStereoPair)) {
        *aux++ = stereo_allpass_.Process(mix);
      } else {
        *aux++ = static_cast<float>(static_cast<int>(mix * 32.0f)) / 32.0f;
      }
    }
  }
}

}  // namespace legion
