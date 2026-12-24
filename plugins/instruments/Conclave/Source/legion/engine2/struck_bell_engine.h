#pragma once

// Copyright 2012 Emilie Gillet.
// Copyright 2026 Lyle Mills.
// SPDX-License-Identifier: MIT
// Changed for Conclave: joined into one header, conditions resolved, brand names in comments removed.

#include "../engine/engine.h"
#include "../config.h"
#include "../util/dsp.h"
#include "../oscillator/sine_oscillator.h"
#include <algorithm>
#include <cmath>




namespace legion {

const size_t kNumBellPartials = 11;

// digital_oscillator.cc:825-826. Partial ratios, in the original 1/128-semitone
// pitch units (kOctave = 12 * 128, digital_oscillator.cc:46) -- converted to
// semitones with /128.0f below, added directly to parameters.note.
const int16_t kBellPartials[kNumBellPartials] = {
  -1284, -1283, -184, -183, 385, 1175, 1536, 2233, 2434, 2934, 3110
};

// digital_oscillator.cc:829-830. Initial per-partial strike amplitude, Q15
// (32768 = unity); see OUTPUT SCALE above for how this becomes a float gain.
const int16_t kBellPartialAmplitudes[kNumBellPartials] = {
  8192, 5488, 8192, 14745, 21872, 13680, 11960, 10895, 10895, 6144, 10895
};

// digital_oscillator.cc:833-834 and :837-838. Per-partial per-BLOCK decay
// multiplier, Q16 (65536 = no decay at all). TIMBRE quadratically blends
// between these two tables; see PARAMETER MAPPING above for the exact
// integer arithmetic reproduced verbatim.
const uint16_t kBellPartialDecayLong[kNumBellPartials] = {
  65533, 65533, 65533, 65532, 65531, 65531, 65530, 65529, 65527, 65523, 65519
};
const uint16_t kBellPartialDecayShort[kNumBellPartials] = {
  65308, 65283, 65186, 65123, 64839, 64889, 64632, 64409, 64038, 63302, 62575
};

// digital_oscillator.cc:894, the literal threshold on the original 0..32767
// parameter_[0] range -- above it the decay update is skipped outright
// ("droning" bell). 32000.0f / 32767.0f = 0.9766 of full TIMBRE travel.
const float kBellDroneThreshold = 32000.0f;

// One the original call to RenderStruckBell is ALWAYS kBlockSize = 24 samples at
// 96 kHz (the original.cc:57,276) = 250 us of wall-clock time, which the decay
// multiplier above is calibrated to. the original' own kBlockSize is 12 samples
// at 48 kHz (the original/dsp/dsp.h:51) -- the SAME 250 us -- so `size == 12` is
// the common case that needs no correction at all; see RATE above for the
// general `round(size / kBellBlockSamples)` step count used otherwise.
const float kBellBlockSamples = 12.0f;

// See OUTPUT SCALE above: partial_f * amplitude_f * 8192, normalised to a
// +-32767 sample by /32768.
const float kBellOutputScale = 0.25f;

// the original COLOR detune, in semitones: parameter_[1] (0..32767) >> 7, /128 to
// convert the original pitch-128 units to semitones. Maximum is (32767 >> 7) /
// 128.0f = 1.9922 st, verified programmatically from the same arithmetic
// PARAMETER MAPPING reproduces at runtime.
const float kBellMaxDetuneSemitones = 1.9921875f;

// TWIST's Decay spread, as the power on each partial's decay deficit
// relative to the longest-lived partial's (stock = the original own spread
// exactly, see THE FOURTH MACRO above). Chosen to taste, not derived.
const float kBellMinDecayPower = 0.0f;
const float kBellStockDecayPower = 1.0f;
const float kBellMaxDecayPower = 2.0f;

// MORPH's Brightness tilt (see THE FOURTH MACRO above). Chosen to taste.
const float kBellBrightnessDepth = 1.5f;

class StruckBellEngine : public Engine {
 public:
  StruckBellEngine() = default;
  ~StruckBellEngine() { }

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
  // the original own int32 Q15 amplitude counter (digital_oscillator.h:134), not
  // a normalised float -- see AMPLITUDE STATE above.
  int32_t amplitude_[kNumBellPartials];
  float phase_sin_[kNumBellPartials];
  float phase_cos_[kNumBellPartials];
  StereoPhaseAllpass<11> stereo_allpass_;

  bool ever_struck_;

  DISALLOW_COPY_AND_ASSIGN(StruckBellEngine);
};

}  // namespace legion

// the original BELL: eleven fixed inharmonic partials, struck once per trigger.





namespace legion {

using namespace std;
using namespace legion_util;

namespace {

// log2(x) for x > 0, to about 1e-4: the float's exponent plus a quartic in
// its mantissa. With legion_util's Exp2Safe it gives the fractional powers below
// without libm's powf/logf, which the firmware does not link.
inline float StruckLog2Approx(float x) {
  union {
    float f;
    uint32_t i;
  } u;
  u.f = x;
  const float exponent = static_cast<float>(
      static_cast<int32_t>((u.i >> 23) & 0xff) - 127);
  u.i = (u.i & 0x007fffffu) | 0x3f800000u;
  const float m = u.f - 1.0f;
  return exponent + ((((-0.08001883f * m + 0.31549743f) * m - 0.67296550f) *
      m + 1.43731336f) * m + 0.00009916f);
}


const float kBellWavSineScale = 32638.0f / 32768.0f;
const float kBellWavSinePedestal = 127.0f / 32768.0f;

// ratio^power through StruckLog2Approx and legion_util's Exp2Safe, kept out of line so
// the eleven-partial loop does not carry eleven inlined copies.
inline float DecayPower(float ratio, float power) {
  return Exp2Safe(power * StruckLog2Approx(ratio));
}

}  // namespace

inline void StruckBellEngine::Init(BufferAllocator* allocator) {
  (void) allocator;
  stereo_allpass_.Init();
  Reset();
}

inline void StruckBellEngine::Reset() {
  for (size_t i = 0; i < kNumBellPartials; ++i) {
    amplitude_[i] = 0;
    phase_sin_[i] = 0.0f;
    phase_cos_[i] = 1.0f;
  }
  ever_struck_ = false;
}

inline void StruckBellEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  // The decay in this engine IS the note's whole loudness envelope,
  // generated internally exactly as the original module has no separate VCA
  // stage -- see the header note on voice.cc's lpg_bypass.
  *already_enveloped = true;

  const bool stereo = kStereoPair;

  const bool unpatched = (parameters.trigger & TRIGGER_UNPATCHED) != 0;
  const bool rising_edge = (parameters.trigger & TRIGGER_RISING_EDGE) != 0;
  // TRIGGER_UNPATCHED has no the original equivalent; this follows the sibling
  // stock engines' "unpatched = sustain" convention -- see the header note.
  const bool self_strike = unpatched && !ever_struck_;
  const bool strike = rising_edge || self_strike;

  if (strike) {
    // MORPH's Brightness tilt applies only at strike -- see THE FOURTH
    // TWIST in the header. At MORPH == 0.5, tilt == 0 and every gain below
    // is exactly 1.0, i.e. the original own fixed amplitudes untouched.
    const float tilt = (parameters.morph - 0.5f) * 2.0f;
    const float half_span = (kNumBellPartials - 1) * 0.5f;
    for (size_t i = 0; i < kNumBellPartials; ++i) {
      const float normalized_index =
          (static_cast<float>(i) - half_span) / half_span;
      float gain = 1.0f + tilt * normalized_index * kBellBrightnessDepth;
      CONSTRAIN(gain, 0.0f, 3.0f);
      // digital_oscillator.cc:873. The amplitude state is the original own int32
      // Q15 counter, not a normalised float -- see AMPLITUDE STATE in the
      // header. At MORPH == 0.5 the gain is exactly 1.0f, so this is the
      // table entry unchanged.
      amplitude_[i] = static_cast<int32_t>(kBellPartialAmplitudes[i] * gain);
      // digital_oscillator.cc:874, `(1L << 30)` of a 32-bit phase
      // accumulator -- a quarter cycle, not phase zero (see the header).
      phase_sin_[i] = 1.0f;
      phase_cos_[i] = 0.0f;
    }
    ever_struck_ = true;
  }

  // TIMBRE: the decay balance, applied once per call at the original own block
  // rate rather than per sample -- see PARAMETER MAPPING and RATE in the
  // header for the derivation. `unpatched` suppresses decay the same way
  // the original own drone threshold does (TRIGGER_UNPATCHED sustain, above).
  const float timbre16 = Floor(parameters.timbre * 32767.0f);
  if (!unpatched && timbre16 < kBellDroneThreshold) {
    // digital_oscillator.cc:898-899, reproduced with the original exact integer
    // truncation (both operands are always >= 0, so floor(x / 2^n) is
    // bit-identical to the arithmetic right shift the original performs).
    const float balance_raw = Floor((32767.0f - timbre16) / 256.0f);
    const float balance = Floor((balance_raw * balance_raw) / 128.0f);

    // TWIST's Decay spread -- see THE FOURTH MACRO in the header.
    const float spread_power = ApplyTwist(
        kBellStockDecayPower, kBellMinDecayPower, kBellMaxDecayPower,
        parameters.twist);

    // The decay multipliers stay in the original Q16 integer domain: the
    // truncation below only reproduces if the multiplier is the same integer
    // the original computes.
    int32_t block_decay[kNumBellPartials];
    int32_t min_deficit = 65536;
    for (size_t i = 0; i < kNumBellPartials; ++i) {
      const float decay_long = kBellPartialDecayLong[i];
      const float decay_short = kBellPartialDecayShort[i];
      // digital_oscillator.cc:900.
      const float decay16 = decay_long -
          Floor(((decay_long - decay_short) * balance) / 128.0f);
      block_decay[i] = static_cast<int32_t>(decay16);
      min_deficit = min(min_deficit, 65536 - block_decay[i]);
    }
    if (min_deficit < 1) {
      min_deficit = 1;
    }

    // One the original call to RenderStruckBell is always 24 samples at 96 kHz =
    // 250 us, and the original' kBlockSize is the same 250 us, so the common case
    // is exactly one step per call; a larger caller block takes
    // proportionally more STEPS rather than a fractional power, because the
    // truncation below is not a smooth exponential and powf() of it would
    // not land on the same integers (see AMPLITUDE STATE in the header).
    const size_t block_samples = static_cast<size_t>(kBellBlockSamples);
    size_t steps = (size + block_samples / 2) / block_samples;
    if (steps < 1) {
      steps = 1;
    }

    // At the stock power of exactly 1.0f the multiplier is left untouched,
    // so decay16 is bit-identical to the original integer -- no rounding slack in
    // the path every stock render takes. Otherwise each partial's deficit is
    // scaled relative to the longest-lived partial's, which stays fixed.
    for (size_t i = 0; i < kNumBellPartials; ++i) {
      int32_t decay16 = block_decay[i];
      if (spread_power != kBellStockDecayPower) {
        const float ratio = static_cast<float>(65536 - block_decay[i]) /
            static_cast<float>(min_deficit);
        float deficit = static_cast<float>(min_deficit) *
            DecayPower(ratio, spread_power);
        CONSTRAIN(deficit, 0.0f, 65536.0f);
        decay16 = static_cast<int32_t>(65536.0f - deficit + 0.5f);
      }
      for (size_t n = 0; n < steps; ++n) {
        // digital_oscillator.cc:901-902, reproduced exactly: the state is an
        // int32 and `>> 16` is an arithmetic shift, so every block truncates
        // DOWN and the partial reaches EXACT zero in finite time. A float
        // `amplitude *= decay / 65536` instead decays smoothly and never
        // reaches zero -- measurably longer (+2.4 dB AC RMS over a 10 s
        // strike at TIMBRE 0.93). The int64 intermediate only matters when
        // MORPH pushes the strike amplitude past the original own table range.
        amplitude_[i] = static_cast<int32_t>(
            (static_cast<int64_t>(amplitude_[i]) * decay16) >> 16);
      }
    }
  }

  // COLOR: the odd/even detune, recomputed for all eleven partials every
  // call (a declared deviation from the original 3-per-call stagger -- see
  // PARAMETER MAPPING in the header) using the original own integer truncation.
  const float color16 = Floor(parameters.harmonics * 32767.0f);
  const float detune_units = Floor(color16 / 128.0f);
  const float detune_semitones = detune_units / 128.0f;

  float increment_sin[kNumBellPartials];
  float increment_cos[kNumBellPartials];
  float increment_ratio[kNumBellPartials];
  const float root_frequency = max(
      1e-7f, NoteToFrequency(parameters.note));
  // the original int32 Q15 amplitude, read out as the float gain the sample loop
  // wants. Held constant across the block exactly as the original holds it.
  float partial_gain[kNumBellPartials];
  for (size_t i = 0; i < kNumBellPartials; ++i) {
    partial_gain[i] = static_cast<float>(amplitude_[i]) * (1.0f / 32768.0f);
    const float ratio_semitones = kBellPartials[i] / 128.0f;
    const float sign = (i & 1) ? 1.0f : -1.0f;
    const float base_note = parameters.note + ratio_semitones +
        sign * detune_semitones;
    const float increment = NoteToFrequency(base_note);
    increment_ratio[i] = increment / root_frequency;
    increment_sin[i] = Sine(increment);
    increment_cos[i] = Sine(increment + 0.25f);
    const float rotation_norm = 1.0f / Sqrt(
        increment_sin[i] * increment_sin[i] +
        increment_cos[i] * increment_cos[i]);
    increment_sin[i] *= rotation_norm;
    increment_cos[i] *= rotation_norm;
  }

  for (size_t s = 0; s < size; ++s) {
    float sum_l = 0.0f;
    float upper = 0.0f;
    for (size_t i = 0; i < kNumBellPartials; ++i) {
      if (parameters.frequency_offset) {
        const float instantaneous_root = max(
            LEGION_BUILD_EXTENDED_TZFM ? -0.49f : 1e-7f,
            root_frequency + parameters.frequency_offset[s]);
        const float increment = LEGION_BUILD_EXTENDED_TZFM
            ? TzfmLimit(instantaneous_root * increment_ratio[i], 0.49f)
            : instantaneous_root * increment_ratio[i];
        increment_sin[i] = Sine(LEGION_BUILD_EXTENDED_TZFM ? TzfmWrap(increment) : increment);
        increment_cos[i] = Sine(LEGION_BUILD_EXTENDED_TZFM ? TzfmWrap(increment + 0.25f) : increment + 0.25f);
        const float rotation_norm = 1.0f / Sqrt(
            increment_sin[i] * increment_sin[i] +
            increment_cos[i] * increment_cos[i]);
        increment_sin[i] *= rotation_norm;
        increment_cos[i] *= rotation_norm;
      }
      const float phase_sin = phase_sin_[i];
      const float phase_cos = phase_cos_[i];
      phase_sin_[i] = phase_sin * increment_cos[i] +
          phase_cos * increment_sin[i];
      phase_cos_[i] = phase_cos * increment_cos[i] -
          phase_sin * increment_sin[i];
      const float contribution =
          (-phase_cos_[i] * kBellWavSineScale + kBellWavSinePedestal) *
          partial_gain[i];
      sum_l += contribution;
      // The five highest partials (+12 st and up) -- AUX's mono voice, see
      // the header's OUT/AUX note.
      if (i >= kNumBellPartials - 5) {
        upper += contribution;
      }
    }

    // digital_oscillator.cc:914, the original CLIP to +-32767 -- CONSTRAIN to
    // +-1.0f is the same bound to within 1/32768 (SPEC R2: a hard clip, not
    // a soft one, matches what the original actually does here).
    float out_sample = sum_l * kBellOutputScale;
    CONSTRAIN(out_sample, -1.0f, 1.0f);
    *out++ = out_sample;

    float aux_sample = stereo
        ? stereo_allpass_.Process(out_sample)
        : upper * kBellOutputScale;
    CONSTRAIN(aux_sample, -1.0f, 1.0f);
    *aux++ = aux_sample;
  }
}

}  // namespace legion
