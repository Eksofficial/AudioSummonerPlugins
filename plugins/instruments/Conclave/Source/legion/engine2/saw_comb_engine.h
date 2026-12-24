#pragma once

// Copyright 2012 Emilie Gillet.
// Copyright 2026 Lyle Mills.
// SPDX-License-Identifier: MIT
// Changed for Conclave: joined into one header, conditions resolved, brand names in comments removed.

#include "../engine/engine.h"
#include "../oscillator/variable_shape_oscillator.h"
#include "../config.h"
#include "../util/dsp.h"
#include "../util/units.h"
#include <algorithm>
#include <cmath>




namespace legion {

// 4,096 at 48 kHz == the original 8,192 at 96 kHz: 85.33 ms, floor 11.72 Hz.
const size_t kSawCombDelaySize = 4096;

// ComputeDelay's ceiling, kHighestNote - kOctave = 140*128 - 12*128, in the
// same 1/128-semitone units the smoother runs in: MIDI 128 = 13.29 kHz.
const int32_t kSawCombPitchCeiling = 16384;

// DigitalOscillator::Render clamps its OWN pitch_ to [0, kHighestNote] =
// [MIDI 0, MIDI 140] BEFORE dispatching to RenderComb
// (digital_oscillator.cc:120-124), so the note the comb offsets from is
// already clamped. the original' note runs to -119 (voice.cc:265), where an
// unclamped port would put the comb up to ten octaves below the module's.
const int32_t kSawCombNoteFloor = 0;
const int32_t kSawCombNoteCeiling = 17920;

// ws_moderate_overdrive, reproduced from its generator
// (the original/resources/waveshapers.py:26-40,62): tanh(2x) sampled at 257 points
// over [-1, 1] with the LAST TWO POINTS EQUAL, mean-centred, scaled to
// +-32766. kSawCombWarpTop is that duplicated point, 255/128 - 1, above
// which the module's interpolation is flat -- which is exactly why its
// maximum feedback is 32728/32768 = 0.998779 rather than 1.0.
const float kSawCombWarpMean = -0.000004360736f;
const float kSawCombWarpScale = 1.037256100043f;
const float kSawCombWarpTop = 0.9921875f;

// The in-loop shelf. ONE_POLE at 0.35 has a Nyquist response of
// 0.35/1.65 = 0.212, so `x + (lp - x) * tilt` has an HF gain of
// (1 - 0.788 * tilt) -- 1.473 at the bright extreme, which is why the
// feedback needs the reciprocal compensation rather than a fixed pre-scale.
const float kSawCombShelfPole = 0.35f;
const float kSawCombShelfHf = 0.788f;
// TWIST's in-loop shelf depth. 0.95 (was 0.6) so a ringing comb dies audibly
// dull at the left and glassy at the right.
const float kSawCombTilt = 0.95f;
// TWIST's output tone tilt: a one-pole split (coefficient 0.08, near 600 Hz),
// the highs scaled by 4^b and the lows by 4^(-b/4), b = TWIST bipolar. It
// acts at any resonance, where the in-loop shelf needs the comb ringing.
const float kSawCombToneSplit = 0.08f;

class SawCombEngine : public Engine {
 public:
  SawCombEngine() = default;
  ~SawCombEngine() { }

  virtual void Init(legion_util::BufferAllocator* allocator);
  virtual void Reset();
  virtual void LoadUserData(const uint8_t* user_data) { }
  virtual void Render(const EngineParameters& parameters,
      float* out,
      float* aux,
      size_t size,
      bool* already_enveloped);
  // Mono: two comb taps a fifth apart on one line. Stereo: two readings of
  // the comb a quarter of the note's period apart; the fifth-below tap moves to
  // mono_aux.
  virtual bool linear_tzfm_capable() const { return true; }
  virtual bool stereo_capable() const { return true; }
  virtual bool fast_fm_capable() const { return true; }

 private:
  VariableShapeOscillator exciter_;
  int16_t* line_;
  uint32_t write_pointer_;
  // the original state_.ffm.previous_sample: the comb pitch in 1/128-semitone
  // units, smoothed by an integer recursion whose `>> 4` floors.
  int32_t filtered_pitch_;
  float loop_lp_;
  float tone_lp_main_;
  float tone_lp_aux_;
  float tone_lp_right_;

  DISALLOW_COPY_AND_ASSIGN(SawCombEngine);
};

}  // namespace legion

// the original saw-into-comb hybrid.






namespace legion {

using namespace std;
using namespace legion_util;

namespace {

// tanh(y) as the [7/6] Pade approximant (Lambert's continued fraction cut at
// 13), not tanhf, which would link newlib's tanhf and expm1f (800 B). Over the
// warp's domain, y in [-2, 1.984], it is within 2.5e-7 of tanh: under 0.01 LSB
// of the table WarpResonance reproduces. SoftLimit, the "Pade form" below, is
// the [3/2].
inline float PadeTanh(float y) {
  const float t = y * y;
  return y * (1.0f + t * (5.0f / 39.0f + t * (2.0f / 715.0f +
      t * (1.0f / 135135.0f)))) /
      (1.0f + t * (6.0f / 13.0f + t * (10.0f / 429.0f +
      t * (4.0f / 19305.0f))));
}

inline float WarpResonance(float x) {
  CONSTRAIN(x, -1.0f, kSawCombWarpTop);
  return kSawCombWarpScale * (PadeTanh(2.0f * x) - kSawCombWarpMean);
}

inline float ReadLine(const int16_t* line, uint32_t write_pointer,
                      float delay) {
  const uint32_t integral = static_cast<uint32_t>(delay);
  const float fractional = delay - static_cast<float>(integral);
  const uint32_t offset = write_pointer + 2 * kSawCombDelaySize - integral;
  const float a = static_cast<float>(
      line[offset & (kSawCombDelaySize - 1)]);
  const float b = static_cast<float>(
      line[(offset - 1) & (kSawCombDelaySize - 1)]);
  return (a + (b - a) * fractional) * (1.0f / 32768.0f);
}

}  // namespace

inline void SawCombEngine::Init(BufferAllocator* allocator) {
  line_ = allocator->Allocate<int16_t>(kSawCombDelaySize);
  exciter_.Init();
  Reset();
}

inline void SawCombEngine::Reset() {
  // ENGINE-SWITCH reset only -- this is NOT called on a trigger, because a
  // strike does nothing on the module (MacroOscillator::Strike reaches
  // DigitalOscillator::Strike, which only sets strike_, and RenderComb never
  // reads it). It IS required here: another engine's buffers alias this line
  // at the same addresses, so a new engine must not read the previous one's
  // memory (R15).
  if (line_) {
    ClearBuffer(line_, kSawCombDelaySize * sizeof(line_[0]));
  }
  exciter_.Init();
  write_pointer_ = 0;
  // the original Init() memsets state_, so its comb-pitch smoother starts at 0 --
  // MIDI 0 -- and glides UP into the note. Seed it the same way; a fixed
  // MIDI 48 seed put a comb glide at the start of every note that the module
  // has no counterpart for.
  filtered_pitch_ = 0;
  loop_lp_ = 0.0f;
  tone_lp_main_ = 0.0f;
  tone_lp_aux_ = 0.0f;
  tone_lp_right_ = 0.0f;
}

inline void SawCombEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  *already_enveloped = false;

  if (!line_) {
    for (size_t i = 0; i < size; ++i) {
      out[i] = 0.0f;
      aux[i] = 0.0f;
    }
    if (kStereoPair && parameters.mono_aux) {
      for (size_t i = 0; i < size; ++i) {
        parameters.mono_aux[i] = 0.0f;
      }
    }
    return;
  }

  const float frequency = NoteToFrequency(parameters.note);

  int32_t note_pitch = static_cast<int32_t>(parameters.note * 128.0f);
  CONSTRAIN(note_pitch, kSawCombNoteFloor, kSawCombNoteCeiling);
  const int32_t target_pitch = note_pitch +
      ((static_cast<int32_t>(parameters.timbre * 32767.0f) - 16384) >> 1);
  // One the original block is 24 samples at 96 kHz; one host block is kBlockSize
  // at 48 kHz. At the stock kBlockSize of 12 that is exactly one update.
  size_t updates = size / kBlockSize;
  if (!updates) {
    updates = 1;
  }
  while (updates--) {
    filtered_pitch_ = (15 * filtered_pitch_ + target_pitch) >> 4;
  }

  // ComputeDelay's own ceiling (digital_oscillator.cc:73-76):
  // kHighestNote - kOctave = 140*128 - 12*128 = MIDI 128 = 13.29 kHz. Above
  // played note ~64 this is what stops the top of TIMBRE.
  int32_t comb_pitch = filtered_pitch_;
  if (comb_pitch >= kSawCombPitchCeiling) {
    comb_pitch = kSawCombPitchCeiling;
  }

  // The ONLY correct delay form: NoteToFrequency returns cycles per sample,
  // so the period is its reciprocal. Multiplying by a sample rate is wrong by
  // fs squared -- about 9.5e6 samples (R6). The upper clamp is the WHOLE
  // line: below MIDI -16 the original ComputeDelay shifts by a negative count and
  // returns 0, which its own `delay_ptr + 2*kCombDelayLength - 0` then reads
  // as a full-line 8,192-tap delay. 4,096 taps at 48 kHz is the same 85.33 ms.
  float delay = 1.0f / max(1e-7f,
      NoteToFrequency(static_cast<float>(comb_pitch) * (1.0f / 128.0f)));
  CONSTRAIN(delay, 2.0f, static_cast<float>(kSawCombDelaySize));

  // AUX taps a fifth BELOW: 1.5x the delay is 2/3 the frequency. Once 1.5x
  // would clamp, INVERT the ratio -- putting that tap a fifth ABOVE -- rather
  // than clamping both taps to the same value, which would collapse the
  // stereo image to mono at the bottom of TIMBRE.
  float delay_aux = delay * 1.5f;
  if (delay_aux > static_cast<float>(kSawCombDelaySize)) {
    delay_aux = delay / 1.5f;
  }
  CONSTRAIN(delay_aux, 2.0f, static_cast<float>(kSawCombDelaySize));

  // HARMONICS is bipolar and warped, exactly as the original warps its knob --
  // including the truncated table top that keeps the loop sub-unity.
  float feedback = WarpResonance(2.0f * parameters.harmonics - 1.0f);

  // TWIST tilts the loop: damped below noon, bright above. (It also tilts the
  // whole output, below, so it is heard without resonance too.)
  const float tilt = ApplyTwist(
      0.0f, kSawCombTilt, -kSawCombTilt, parameters.twist);

  // The shelf's HF gain is (1 - 0.788 * tilt), so on the bright side the loop
  // is amplified at HF and a fixed pre-scale does not cancel it: the spec's
  // 1/(1 + 0.6*max(-tilt,0)) leaves a net HF loop gain of 1.083 and the comb
  // self-oscillates well below the HARMONICS setting that should do it.
  // Divide by the ACTUAL shelf peak instead. H(z) = (1 - tilt) + tilt*L(z)
  // is exactly 1 at DC for any tilt and 1 - 0.788*tilt at Nyquist, so its
  // peak is 1 on the damping half and 1 + 0.788*|tilt| on the bright half --
  // which this cancels. The loop's peak gain is therefore |feedback|, and
  // WarpResonance caps that at 0.998779: no further bound is needed, and the
  // one that used to sit here assumed a peak of 1 + |tilt| and so cut 4 dB
  // of resonance range off the damping half for no stability reason.
  feedback *= 1.0f / (1.0f - kSawCombShelfHf * min(tilt, 0.0f));

  // MORPH morphs the exciter from a saw to a narrowing pulse. waveshape 0.5
  // is the saw and 1.0 the square (0.0 would be a triangle).
  const float waveshape = 0.5f + 0.5f * parameters.morph;
  const float pw = 0.5f - 0.25f * parameters.morph;

  // VariableShapeOscillator::Render WRITES rather than accumulates, so the
  // exciter needs its own scratch. Sized off kMaxBlockSize.
  float exciter[kMaxBlockSize];
  if (parameters.frequency_offset) {
    exciter_.RenderLinearFm(
        frequency, pw, waveshape, parameters.frequency_offset, exciter, size);
  } else {
    exciter_.Render(frequency, pw, waveshape, exciter, size);
  }

  // TWIST's output tone tilt (see kSawCombToneSplit). Noon skips it, so the
  // detent stays bit-identical to the untilted engine.
  const float tone = 2.0f * parameters.twist - 1.0f;
  const bool tone_active = tone != 0.0f;
  const float tone_high = tone_active ? SemitonesToRatioSafe(24.0f * tone) : 1.0f;
  const float tone_low = tone_active ? SemitonesToRatioSafe(-6.0f * tone) : 1.0f;

  // Stereo: each side reads the line an eighth of the note's period either
  // side of the loop's tap, so both carry the full comb, at equal level, a
  // quarter period apart. (A complementary comb -- the dry exciter subtracted
  // on the right -- put the note's harmonics in that channel's notches and left
  // it 7 dB down; keeping the left as mono and moving only the right left it
  // 2 dB down.) The fifth-below tap moves to mono_aux.
  const bool stereo = kStereoPair;
  float* mono_aux = parameters.mono_aux;
  const float eighth_period = 0.125f / frequency;

  for (size_t i = 0; i < size; ++i) {
    const float in = exciter[i];
    float sample_delay = delay;
    float sample_delay_aux = delay_aux;
    if (parameters.frequency_offset && !parameters.extended_tzfm_active()) {
      float root_frequency = frequency + parameters.frequency_offset[i];
      if (root_frequency < 1.0e-7f) {
        root_frequency = 1.0e-7f;
      }
      const float inverse_ratio = frequency / root_frequency;
      sample_delay *= inverse_ratio;
      sample_delay_aux *= inverse_ratio;
      CONSTRAIN(sample_delay, 2.0f, static_cast<float>(kSawCombDelaySize));
      CONSTRAIN(
          sample_delay_aux, 2.0f, static_cast<float>(kSawCombDelaySize));
    }
    const float delayed = ReadLine(line_, write_pointer_, sample_delay);
    const float delayed_aux =
        ReadLine(line_, write_pointer_, sample_delay_aux);

    // In-loop shelf, then the original write-back: resonance times the echo plus
    // half the exciter, clipped.
    loop_lp_ += (delayed - loop_lp_) * kSawCombShelfPole;
    const float shaped = delayed + (loop_lp_ - delayed) * tilt;
    float written = (shaped * feedback + 0.5f * in) * 32768.0f;
    // the original `CLIP(feedback)` -- the int16 rails, not +-1.0.
    CONSTRAIN(written, -32768.0f, 32767.0f);
    // ROUND, and scale by 32768 to match the 1/32768 ReadLine uses, so the
    // store/load round trip has gain exactly 1 and no bias -- as the original does,
    // its line holding exact integers. `written * 32767.0f` with a truncating
    // cast instead put a 3.1e-5 per-pass loss (the 32767/32768 scale) and a
    // ~0.5 LSB bias toward zero in the loop, of the same order as the 6.1e-5
    // the maximum feedback leaves. MEASURED: worth under 0.05 dB on every A/B
    // case, including the two extreme-feedback ones -- it is kept because it
    // is what the module does, not because it moved a number.
    line_[write_pointer_ & (kSawCombDelaySize - 1)] = static_cast<int16_t>(
        written + (written >= 0.0f ? 0.5f : -0.5f));
    ++write_pointer_;

    // the original `out = (in + (delayed_sample << 1)) >> 1` and its HARD
    // `CLIP(out)` (digital_oscillator.cc:277-278). Not SoftClip: SoftLimit
    // attenuates everywhere below the rail, not only at it.
    float main_out = 0.5f * in + delayed;
    float right_out = 0.0f;
    if (stereo) {
      float left_delay = sample_delay - eighth_period;
      float right_delay = sample_delay + eighth_period;
      CONSTRAIN(left_delay, 2.0f, static_cast<float>(kSawCombDelaySize));
      CONSTRAIN(right_delay, 2.0f, static_cast<float>(kSawCombDelaySize));
      // write_pointer_ has already advanced past this sample's write.
      main_out = 0.5f * in + ReadLine(line_, write_pointer_ - 1, left_delay);
      right_out = 0.5f * in + ReadLine(line_, write_pointer_ - 1, right_delay);
    }
    float aux_out = 0.5f * in + delayed_aux;
    if (tone_active) {
      tone_lp_main_ += kSawCombToneSplit * (main_out - tone_lp_main_);
      tone_lp_aux_ += kSawCombToneSplit * (aux_out - tone_lp_aux_);
      main_out = tone_low * tone_lp_main_ + \
          tone_high * (main_out - tone_lp_main_);
      aux_out = tone_low * tone_lp_aux_ + tone_high * (aux_out - tone_lp_aux_);
    } else {
      tone_lp_main_ = main_out;
      tone_lp_aux_ = aux_out;
    }
    CONSTRAIN(main_out, -1.0f, 1.0f);
    out[i] = main_out;
    CONSTRAIN(aux_out, -1.0f, 1.0f);
    if (stereo) {
      if (tone_active) {
        tone_lp_right_ += kSawCombToneSplit * (right_out - tone_lp_right_);
        right_out = tone_low * tone_lp_right_ +
            tone_high * (right_out - tone_lp_right_);
      } else {
        tone_lp_right_ = right_out;
      }
      CONSTRAIN(right_out, -1.0f, 1.0f);
      if (mono_aux) {
        mono_aux[i] = aux_out;
      }
      aux[i] = right_out;
    } else {
      aux[i] = aux_out;
    }
  }
}

}  // namespace legion
