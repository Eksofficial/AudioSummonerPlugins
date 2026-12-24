#pragma once

// Copyright 2012 Emilie Gillet.
// Copyright 2026 Lyle Mills.
// SPDX-License-Identifier: MIT
// Changed for Conclave: joined into one header, conditions resolved, brand names in comments removed.

#include "../engine/engine.h"
#include "../oscillator/oscillator.h"
#include "../util/dsp.h"
#include "../util/units.h"
#include "../config.h"
#include "vowel_fof_data.h"
#include "../oscillator/sine_oscillator.h"
#include <algorithm>




namespace legion {

const int kVowelFofNumFormants = 5;
const int kVowelFofGridSize = 5;

// the original `notch = in - (svf_bp >> 6)`: Q = 64.
const float kVowelFofDamping = 1.0f / 64.0f;

// `out += svf_bp[i] * amplitudes[0] >> 17` with amplitudes[0] = 16384 is a
// gain of 0.125 per formant.
const float kVowelFofOutputScale = 0.125f;

// the original excites the bank with a UNIPOLAR saw: `next_saw_sample += phase >> 17`
// yields 0..32767, i.e. 0..1 with a mean of 0.5. the original' Oscillator builds that
// same 0..1 saw internally -- same BLEP polynomial, `0.5 t^2` either side --
// and then emits `2 * this_sample - 1`, so `0.5f * (x + 1.0f)` recovers the original
// sample exactly.
//
// The DC is load-bearing, not decoration. The Chamberlin lowpass state settles
// at its input's DC, so on hardware it sits at half scale and hard-clips
// against +-1 on 5-21% of samples; that clipping is where most of this engine's
// ring comes from. An earlier revision matched only the peak-to-peak with a
// bipolar saw centred on zero, whose state clipped on 1-8% of samples, and it
// cost 2.0-2.9 dB of level wherever the excitation is dense.
const float kVowelFofExcitationScale = 0.5f;

const float kVowelFofSourceGain = 0.387f;

const float kVowelFofStereoMakeup = 2.21f;

// The Vox Humana's controls (see the top of this header). The celeste rank is
// tuned 2 to 11 cents sharp across MORPH; the tremulant is an organ's wind
// wobble, 6.4 Hz to the right of the TWIST detent and 4.2 Hz to the left,
// moving the level down by up to 32% and the pitch by up to 14 cents.
const float kVowelFofCelesteMinCents = 2.0f;
const float kVowelFofCelesteSpanCents = 9.0f;
const float kVowelFofFastTremulantHz = 6.4f;
const float kVowelFofSlowTremulantHz = 4.2f;
const float kVowelFofTremulantDepth = 0.32f;
const float kVowelFofTremulantSemitones = 0.14f;

class VowelFofEngine : public Engine {
 public:
  VowelFofEngine() = default;
  ~VowelFofEngine() { }

  virtual void Init(legion_util::BufferAllocator* allocator);
  virtual void Reset();
  virtual void LoadUserData(const uint8_t* user_data) { }
  virtual void Render(const EngineParameters& parameters,
      float* out,
      float* aux,
      size_t size,
      bool* already_enveloped);
  // Pattern B: mono AUX is the glottal source; the stereo branch replaces it
  // with the reversed formant weighting so L/R stay a matched pair.
  virtual bool stereo_capable() const { return kStereoPair; }
  virtual bool linear_tzfm_capable() const { return true; }
  virtual bool fast_fm_capable() const { return true; }

 private:
  Oscillator excitation_;
  float svf_lp_[kVowelFofNumFormants];
  float svf_bp_[kVowelFofNumFormants];
  uint32_t noise_state_;
  // The Vox Humana: the celeste rank and the tremulant's phase.
  Oscillator celeste_;
  float tremulant_phase_;

  DISALLOW_COPY_AND_ASSIGN(VowelFofEngine);
};

}  // namespace legion

// the original VFOF: a bank of five narrow SVFs excited by a band-limited saw,
// played as a Vox Humana organ stop (see the header).





namespace legion {

using namespace std;
using namespace legion_util;

namespace {

// the original InterpolateFormantParameter: bilinear across the register x vowel
// grid, per formant. The tables are vendored in the original own
// [register][vowel][formant] order, so x -- the OUTER index -- is the REGISTER
// and y is the vowel, exactly as `InterpolateFormantParameter(table,
// parameter_[1], parameter_[0], i)` reads them on hardware.
inline float InterpolateFormant(
    const int16_t* table, float voice_register, float vowel, int formant) {
  const float x = voice_register * static_cast<float>(kVowelFofGridSize - 1);
  const float y = vowel * static_cast<float>(kVowelFofGridSize - 1);
  int xi = static_cast<int>(x);
  int yi = static_cast<int>(y);
  CONSTRAIN(xi, 0, kVowelFofGridSize - 2);
  CONSTRAIN(yi, 0, kVowelFofGridSize - 2);
  const float xf = x - static_cast<float>(xi);
  const float yf = y - static_cast<float>(yi);
  const int stride = kVowelFofGridSize * kVowelFofNumFormants;
  const float a = static_cast<float>(
      table[xi * stride + yi * kVowelFofNumFormants + formant]);
  const float b = static_cast<float>(
      table[(xi + 1) * stride + yi * kVowelFofNumFormants + formant]);
  const float c = static_cast<float>(
      table[xi * stride + (yi + 1) * kVowelFofNumFormants + formant]);
  const float d = static_cast<float>(
      table[(xi + 1) * stride + (yi + 1) * kVowelFofNumFormants + formant]);
  const float ab = a + (b - a) * xf;
  const float cd = c + (d - c) * xf;
  return ab + (cd - ab) * yf;
}

// One formant of the bank: excite, run the Chamberlin SVF, return the bandpass
// tap. Factored out only so the two aux-mode loops below cannot drift apart --
// it is `inline` and both call sites expand it, so the split costs flash for a
// second copy but nothing at run time.
inline float RenderFormant(
    int k,
    float saw,
    float noise,
    float noise_makeup,
    float breath,
    float f,
    float* svf_lp,
    float* svf_bp) {
  const float in = saw + (noise * noise_makeup - saw) * breath;
  const float notch = in - svf_bp[k] * kVowelFofDamping;
  svf_lp[k] += f * svf_bp[k];
  CONSTRAIN(svf_lp[k], -1.0f, 1.0f);
  const float hp = notch - svf_lp[k];
  svf_bp[k] += f * hp;
  CONSTRAIN(svf_bp[k], -1.0f, 1.0f);
  // The two CONSTRAINs above ARE the original two `CLIP(...)`s: the state is bounded
  // to +-1 inside the resonant loop, every sample, at full scale. the original then
  // reads that clipped state straight into the sum (`out += svf_bp[i] *
  // amplitudes[0] >> 17`) with no saturator, so there is none here either. An
  // earlier revision returned SoftClip(svf_bp[k]) on top of the CONSTRAIN,
  // which is a second nonlinearity the module does not have; it attenuates
  // well inside full scale (-0.6 dB at 0.5, -2.2 dB at 1.0) and cost 0.6-1.3 dB
  // of level.
  return svf_bp[k];
}

// One rank's saw for the block. Out of line so the two ranks share one copy
// of the oscillator's render instead of inlining it twice.
inline void RenderRank(
    Oscillator* oscillator,
    float frequency,
    const EngineParameters& parameters,
    float* out,
    size_t size) {
  oscillator->RenderLinearFm<OSCILLATOR_SHAPE_SAW>(
      frequency, 0.0f, parameters.frequency_offset, out, size);
}

}  // namespace

inline void VowelFofEngine::Init(BufferAllocator* allocator) {
  (void) allocator;
  excitation_.Init();
  celeste_.Init();
  tremulant_phase_ = 0.0f;
  Reset();
}

inline void VowelFofEngine::Reset() {
  for (int i = 0; i < kVowelFofNumFormants; ++i) {
    svf_lp_[i] = 0.0f;
    svf_bp_[i] = 0.0f;
  }
  noise_state_ = 0x21f2ac31;
}

inline void VowelFofEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  *already_enveloped = false;

  if (parameters.trigger & TRIGGER_RISING_EDGE) {
    Reset();
  }

  // THE REGISTER FOLLOWS THE NOTE: C2 (36) is the bass table, C6 (84) the
  // soprano, so a high note is never sung through bass formants.
  float voice_register = (parameters.note - 36.0f) * (1.0f / 48.0f);
  CONSTRAIN(voice_register, 0.0f, 1.0f);

  // TWIST is the TREMULANT, off at the detent: a wind-pressure wobble in
  // level and a little pitch at a fixed rate -- slow to the left of noon,
  // fast to the right, deeper towards either end.
  const float tremulant_depth = parameters.twist < 0.5f
      ? 1.0f - 2.0f * parameters.twist
      : 2.0f * parameters.twist - 1.0f;
  float tremulant_ratio = 1.0f;
  float tremulant_gain = 1.0f;
  if (tremulant_depth > 0.0f) {
    const float rate = parameters.twist < 0.5f
        ? kVowelFofSlowTremulantHz : kVowelFofFastTremulantHz;
    tremulant_phase_ += rate * static_cast<float>(size) / kSampleRate;
    if (tremulant_phase_ >= 1.0f) {
      tremulant_phase_ -= 1.0f;
    }
    const float s = Sine(tremulant_phase_);
    tremulant_ratio = SemitonesToRatio(
        kVowelFofTremulantSemitones * tremulant_depth * s);
    tremulant_gain = 1.0f -
        kVowelFofTremulantDepth * tremulant_depth * (0.5f + 0.5f * s);
  }
  const float frequency = NoteToFrequency(parameters.note) * tremulant_ratio;

  // MORPH is the CELESTE: a second rank tuned sharp fades in over the first
  // half of the knob, and the beating between the ranks quickens across the
  // whole of it. Both ranks share the bank and the tremulant. At zero the
  // second rank is not rendered.
  float celeste = 2.0f * parameters.morph;
  CONSTRAIN(celeste, 0.0f, 1.0f);

  const bool stereo = kStereoPair;

  float f[kVowelFofNumFormants];
  float raw_amplitude[kVowelFofNumFormants];
  float amplitude[kVowelFofNumFormants];
  float amplitude_aux[kVowelFofNumFormants];
  float noise_makeup[kVowelFofNumFormants];

  for (int i = 0; i < kVowelFofNumFormants; ++i) {
    // The register (the tables' outer index) and TIMBRE the VOWEL, in the
    // order `parameter_[1]` / `parameter_[0]` read them in the original.
    const float note = InterpolateFormant(
        kVowelFofFrequency, voice_register, parameters.timbre, i) *
        (1.0f / 128.0f);
    const float formant_frequency = NoteToFrequency(note);
    // Chamberlin f = 2 sin(pi fc / fs); Sine(x) is sin(2 pi x), so the
    // argument is half the normalized frequency.
    float coefficient = 2.0f * Sine(0.5f * formant_frequency);
    CONSTRAIN(coefficient, 0.0f, 1.0f);
    f[i] = coefficient;

    raw_amplitude[i] = InterpolateFormant(
        kVowelFofAmplitude, voice_register, parameters.timbre, i) *
        (1.0f / 16384.0f);
    // Every formant voiced at unity, as the amplitudes[0] read does on
    // hardware; the tremulant swells and sinks them together.
    amplitude[i] = tremulant_gain;

    // A Q = 64 bandpass has bandwidth fc/64, so noise through a high formant
    // carries far more energy than through a low one. Level it by 1/sqrt(f).
    noise_makeup[i] = Sqrt(0.02f / max(coefficient, 1e-4f));
  }

  const float breath = parameters.harmonics;

  // The stereo AUX weighting is the table's own balance REVERSED, at full
  // strength, against OUT's flat one. (An earlier revision scaled the reversal
  // by a formant tilt that was zero at the detent, which made L and R
  // bit-identical in the state the voice ships in.) OUT is untouched by any of
  // this, so switching aux mode never changes it.
  if (stereo) {
    for (int i = 0; i < kVowelFofNumFormants; ++i) {
      amplitude_aux[i] = kVowelFofStereoMakeup * tremulant_gain *
          raw_amplitude[kVowelFofNumFormants - 1 - i];
    }
  }

  // Mono AUX carries the source that drives the bank, so it needs ONE noise
  // makeup rather than the per-formant ones -- there is no formant to level it
  // against. The mean of the five keeps the saw-to-noise crossfade at roughly
  // constant loudness across HARMONICS, which is what the per-formant makeups
  // do inside the bank.
  float source_makeup = 0.0f;
  if (!stereo) {
    for (int i = 0; i < kVowelFofNumFormants; ++i) {
      source_makeup += noise_makeup[i];
    }
    source_makeup *= 1.0f / static_cast<float>(kVowelFofNumFormants);
  }

  // Render the exciter for the whole block in one call. Asking for a single
  // sample at a time makes the oscillator rebuild its parameter interpolators
  // once per sample rather than once per block: 77% of the CPU budget against
  // 72%. The five-filter bank is the rest and is irreducible.
  float excitation[kMaxBlockSize];
  RenderRank(&excitation_, frequency, parameters, excitation, size);

  // The celeste rank, mixed into the exciter in place. the original unipolar saw
  // is 0.5 * (x + 1); the two ranks' unipolar saws are summed in power, so
  // the AC part goes into `excitation` (keeping mono AUX DC-free) and the DC
  // the bank sees -- 0.5 alone, a little more with the second rank -- into
  // `saw_dc`. With MORPH at zero this is the stock exciter exactly.
  float saw_dc = kVowelFofExcitationScale;
  if (celeste > 0.0f) {
    const float celeste_frequency = frequency * SemitonesToRatio(
        (kVowelFofCelesteMinCents + kVowelFofCelesteSpanCents *
            parameters.morph) * 0.01f);
    float second[kMaxBlockSize];
    RenderRank(&celeste_, celeste_frequency, parameters, second, size);
    const float norm = 1.0f / Sqrt(1.0f + celeste * celeste);
    for (size_t i = 0; i < size; ++i) {
      excitation[i] = (excitation[i] + celeste * second[i]) * norm;
    }
    saw_dc = kVowelFofExcitationScale * (1.0f + celeste) * norm;
  }

  // The two aux modes get their OWN sample loop rather than sharing one with a
  // branch inside it. The branch would sit in the FIVE-iteration formant loop,
  // where gcc 4.8 re-evaluates it per tap rather than hoisting: measured, the
  // shared-loop form cost 388.7 instructions/sample against this one's 367.9 --
  // 75% of budget against 71%, so the shared form turned a saving into a
  // REGRESSION against the 72% this engine started at, on the tightest engine
  // in the port. Keep the two loops separate.
  if (stereo) {
    for (size_t i = 0; i < size; ++i) {
      // the original unipolar 0..1 saw. the original' Oscillator builds the same 0..1 saw
      // and emits `2 * this_sample - 1`, so this undoes exactly that.
      const float saw = kVowelFofExcitationScale * excitation[i] + saw_dc;

      noise_state_ = noise_state_ * 1664525u + 1013904223u;
      const float noise = static_cast<float>(noise_state_ >> 9) * \
          (1.0f / 8388608.0f) - 1.0f;

      float sum = 0.0f;
      float sum_aux = 0.0f;
      for (int k = 0; k < kVowelFofNumFormants; ++k) {
        const float tap = RenderFormant(
            k, saw, noise, noise_makeup[k], breath, f[k], svf_lp_, svf_bp_);
        sum += tap * amplitude[k];
        sum_aux += tap * amplitude_aux[k];
      }

      out[i] = kVowelFofOutputScale * sum;
      aux[i] = kVowelFofOutputScale * sum_aux;
    }
  } else {
    for (size_t i = 0; i < size; ++i) {
      // `source` is the DC-free form, which is what AUX wants -- a DC offset on
      // an output is a headroom loss and nothing else. `saw` adds the offset
      // back to recover the original unipolar 0..1 saw for the bank, where the DC is
      // load-bearing (it is what parks the lowpass state in its clipping
      // region).
      const float source = excitation[i] * kVowelFofExcitationScale;
      const float saw = source + saw_dc;

      noise_state_ = noise_state_ * 1664525u + 1013904223u;
      const float noise = static_cast<float>(noise_state_ >> 9) * \
          (1.0f / 8388608.0f) - 1.0f;

      float sum = 0.0f;
      for (int k = 0; k < kVowelFofNumFormants; ++k) {
        const float tap = RenderFormant(
            k, saw, noise, noise_makeup[k], breath, f[k], svf_lp_, svf_bp_);
        sum += tap * amplitude[k];
      }

      out[i] = kVowelFofOutputScale * sum;
      // Mono AUX: the glottal source, ahead of the bank -- the saw crossfaded
      // to noise by HARMONICS, at one neutral makeup. The raw-exciter idiom
      // (inharmonic-string, modal-resonator, particle-noise), and the natural
      // sibling of speech, whose AUX is its secondary path.
      aux[i] = kVowelFofSourceGain * \
          (source + (noise * source_makeup - source) * breath);
    }
  }
}

}  // namespace legion
