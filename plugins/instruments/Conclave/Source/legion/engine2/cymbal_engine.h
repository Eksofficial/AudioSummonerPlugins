#pragma once

// Copyright 2012 Emilie Gillet.
// Copyright 2026 Lyle Mills.
// SPDX-License-Identifier: MIT
// Changed for Conclave: joined into one header, conditions resolved, brand names in comments removed.

#include "../engine/engine.h"
#include "../config.h"
#include "../util/parameter_interpolator.h"
#include "../util/units.h"
#include <algorithm>
#include <cmath>




namespace legion {

// Root offset, digital_oscillator.cc:2468: `(40 << 7) + (pitch_ >> 1)` is
// 40 semitones plus HALF the played note, in the original 128-counts-per-semitone
// units -- i.e. 40.0f + note * 0.5f in semitones.
const float kCymbalRootOffsetSemitones = 40.0f;

// The five non-root partials' ratios to the root, digital_oscillator.cc:
// 2472-2476 (`root * C_k >> 4`, root = increments[0] >> 10, so
// ratio_k = C_k / 16384). MORPH's Spread scales each (ratio - 1.0) around
// unity; 1.0x (MORPH at 0.5) is the module's own voicing.
const float kCymbalPartialRatio1 = 24273.0f / 16384.0f;
const float kCymbalPartialRatio2 = 12561.0f / 16384.0f;
const float kCymbalPartialRatio3 = 18417.0f / 16384.0f;
const float kCymbalPartialRatio4 = 22452.0f / 16384.0f;
const float kCymbalPartialRatio5 = 31858.0f / 16384.0f;

// digital_oscillator.cc:2477: the raw-noise side's clock fires 24x per cycle
// of the root note.
const float kCymbalNoiseClockMultiplier = 24.0f;

// Comparator-sum scale, digital_oscillator.cc:2503 (`hat_noise *= 5461`),
// normalized: 5461/32768, half of full scale for headroom ahead of the
// bandpass.
const float kCymbalMetallicScale = 5461.0f / 32768.0f;

// TIMBRE -> cutoff table index, digital_oscillator.cc:2480 (`parameter_[0] >>
// 1`) then Interpolate824's top-8-bit indexing (`>> 7` more, svf.h:80-81,
// `frequency_ << 17` then `>> 24`): combined, index = parameter_[0] / 256,
// continuous as TIMBRE * 32767 / 256.
const float kCymbalToneIndexRange = 32767.0f / 256.0f;

// The cutoff table's own closed form, lookup_tables.py:98
// (`440 * 2^((i-69)/12)`), and its 1/8-of-sample-rate clamp (lookup_tables.py
// :99-100), evaluated against kCymbalOversampledRate below -- the original OWN
// rate, unmodified. See the header's RATE section for why a single-rate
// re-derivation of this cap (against kSampleRate, 48 kHz) measures badly
// and this port oversamples instead. This axis does not track pitch
// (PITCH above), so it is a flat rate either way, never
// kCorrectedSampleRate.
const float kCymbalCutoffCapFraction = 1.0f / 8.0f;

// The SVF recursion runs 2x oversampled to reach this rate -- the original own
// 96 kHz operating rate, unmodified (see the header's RATE section).
const float kCymbalOversampledRate = 96000.0f;

// The two REALIZED lut_svf_damp values the original reads at its two hardwired
// resonance_ settings (digital_oscillator.cc:2458,2461), extracted via the
// exact Interpolate824 arithmetic against resources.cc:181 -- see the
// header's TABLES section for the index/frac these came from.
// The raw table words are divided by 32768, not 32767: Svf::Process spends
// them as `bp_ * damp >> 15` (svf.h:91), so the realized float coefficient is
// word/2^15 regardless of the 32767 scale the table was BUILT with
// (lookup_tables.py:111).
const float kCymbalDampBandpassStock = 14751.0f / 32768.0f;
const float kCymbalDampHighpassStock = 33089.0f / 32768.0f;

// TWIST's Resonance range: multipliers on the two damp constants above.
// 3.0x at TWIST 0 (well damped), 0.2x at TWIST 1 (near-ringing) -- verified
// not to diverge at either extreme combined with TIMBRE's own extremes (the
// per-step state clip in the .cc bounds it regardless).
const float kCymbalResonanceMinScale = 3.0f;
const float kCymbalResonanceMaxScale = 0.2f;

// MORPH's Spread range: 0x (unison) through 1.0x (the module, at MORPH 0.5)
// to 2.0x (double the module's spread).
const float kCymbalSpreadMax = 2.0f;

// The opposing offset stereo applies to COLOR itself, on top of giving the
// raw-noise side its own independent RNG stream -- the same small-splay idea
// fold_engine.h's kFoldStereoBlend uses for its own two-source crossfade.
const float kCymbalStereoBlend = 0.15f;

class CymbalEngine : public Engine {
 public:
  CymbalEngine() : morph_cubic_(true) { }
  ~CymbalEngine() { }

  // MORPH's response: true (the default since 2026-10-05, chosen by ear on
  // hardware) bends it into a cubic around noon, 0.5 + 0.5 * (2m - 1)^3 of the
  // same range; false is the original linear sweep. Same
  // endpoints, still continuous with no flat zone, but the module's own voicing
  // at noon stops being a needle to thread -- see the MORPH comment in Render().
  // Set at registration, before Init(); neither Init() nor Reset() touches it.
  void set_morph_cubic(bool cubic) { morph_cubic_ = cubic; }

  virtual void Init(legion_util::BufferAllocator* allocator);
  virtual void Reset();
  virtual void LoadUserData(const uint8_t* user_data) { }
  virtual void Render(const EngineParameters& parameters,
      float* out,
      float* aux,
      size_t size,
      bool* already_enveloped);
  virtual bool linear_tzfm_capable() const { return true; }
  virtual bool stereo_capable() const { return kStereoPair; }

 private:
  // The six comparator phases (root + five detuned partials), shared by both
  // stereo channels -- see the header's stereo note for why this side is
  // never duplicated.
  float partial_phase_[6];

  // Bandpass (metallic) Chamberlin state, one instance, shared.
  float bp_lp_;
  float bp_bp_;

  // The raw-noise side: clock phase, LCG state, and highpass Chamberlin
  // state, duplicated per channel (index 1 used only in stereo, R14).
  float noise_clock_[2];
  uint32_t rng_state_[2];
  float hp_lp_[2];
  float hp_bp_[2];

  // Smoothed crossfade (COLOR).
  float xfade_;

  bool morph_cubic_;

  DISALLOW_COPY_AND_ASSIGN(CymbalEngine);
};

}  // namespace legion

// the original CYMBAL: six comparator-summed square oscillators through a
// resonant bandpass, crossfaded against clocked sample-and-held noise
// through a resonant highpass.




namespace legion {

using namespace legion_util;

namespace {

// The Chamberlin recursion the original/svf.h:78-97 runs in integer, reproduced
// here in float. Both variants clip `lp`/`bp` STATE after every step
// (svf.h:93,96), on top of the caller's own clip of whichever output is
// actually read (digital_oscillator.cc:2505,2509) -- matching
// kick_engine.cc's own port of the same recursion rather than
// legion_util::NaiveSvf, whose only accurate-frequency path fixes damp at
// `1 / resonance` and so cannot hold the original two REALIZED damp constants
// this engine needs (see cymbal_engine.h TABLES).
inline float ChamberlinBandpass(
    float* lp, float* bp, float in, float f, float damp) {
  const float notch = in - *bp * damp;
  *lp += f * (*bp);
  CONSTRAIN(*lp, -1.0f, 1.0f);
  const float hp = notch - *lp;
  *bp += f * hp;
  CONSTRAIN(*bp, -1.0f, 1.0f);
  return *bp;
}

inline float ChamberlinHighpass(
    float* lp, float* bp, float in, float f, float damp) {
  const float notch = in - *bp * damp;
  *lp += f * (*bp);
  CONSTRAIN(*lp, -1.0f, 1.0f);
  float hp = notch - *lp;
  *bp += f * hp;
  CONSTRAIN(*bp, -1.0f, 1.0f);
  CONSTRAIN(hp, -1.0f, 1.0f);
  return hp;
}

}  // namespace

inline void CymbalEngine::Init(BufferAllocator* allocator) {
  (void) allocator;
  Reset();
}

inline void CymbalEngine::Reset() {
  for (int p = 0; p < 6; ++p) {
    partial_phase_[p] = 0.0f;
  }
  bp_lp_ = 0.0f;
  bp_bp_ = 0.0f;
  for (int channel = 0; channel < 2; ++channel) {
    noise_clock_[channel] = 0.0f;
    hp_lp_[channel] = 0.0f;
    hp_bp_[channel] = 0.0f;
  }
  // Channel 0 starts where the original own `hat.rng_state` starts: 0, from
  // DigitalOscillator::Init()'s `memset(&state_, 0, ...)`
  // (digital_oscillator.h:247). Channel 1 -- the stereo-only stream -- MUST
  // start somewhere else: the two channels' clocks are driven by the same
  // root note and step in lockstep, so an LCG seeded identically would stay
  // bit-identical forever and the "second, independent raw-noise stream"
  // would be the first one twice. Any non-zero seed decorrelates it (the LCG
  // has full 2^32 period); this one is the golden-ratio constant. Seeding at
  // Reset costs the mono path nothing -- channel 0's sequence is untouched
  // (SPEC R14).
  rng_state_[0] = 0u;
  rng_state_[1] = 0x9e3779b9u;
  xfade_ = 0.5f;
}

inline void CymbalEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  // RenderCymbal has no envelope of its own -- see cymbal_engine.h's opening
  // note. the original' own voice-level DECAY/TRIGGER envelope does the enveloping
  // a Cymbal patch is played with, the same as Fold and Particle Burst.
  *already_enveloped = false;

  const bool stereo = kStereoPair;
  const int num_channels = stereo ? 2 : 1;

  // Root note: digital_oscillator.cc:2468, `(40 << 7) + (pitch_ >> 1)` --
  // 40 semitones plus HALF the played note. NoteToFrequency folds in
  // kCorrectedSampleRate (SPEC R6); see cymbal_engine.h PITCH.
  const float frequency0 = NoteToFrequency(
      kCymbalRootOffsetSemitones + parameters.note * 0.5f);

  // MORPH: Spread. 1.0x (MORPH 0.5) is the module's own voicing
  // (digital_oscillator.cc:2472-2476).
  // Optionally cubic about noon -- same ends, wider hold on the module's own
  // voicing. See set_morph_cubic.
  const float morph_u = 2.0f * parameters.morph - 1.0f;
  const float spread = morph_cubic_
      ? kCymbalSpreadMax * (0.5f + 0.5f * morph_u * morph_u * morph_u)
      : parameters.morph * kCymbalSpreadMax;

  float increment[6];
  increment[0] = frequency0;
  increment[1] = frequency0 * (1.0f + (kCymbalPartialRatio1 - 1.0f) * spread);
  increment[2] = frequency0 * (1.0f + (kCymbalPartialRatio2 - 1.0f) * spread);
  increment[3] = frequency0 * (1.0f + (kCymbalPartialRatio3 - 1.0f) * spread);
  increment[4] = frequency0 * (1.0f + (kCymbalPartialRatio4 - 1.0f) * spread);
  increment[5] = frequency0 * (1.0f + (kCymbalPartialRatio5 - 1.0f) * spread);

  // digital_oscillator.cc:2477: the raw-noise clock fires 24x per root cycle.
  const float noise_clock_increment = frequency0 * kCymbalNoiseClockMultiplier;

  const float played_root = std::max(
      1e-7f, NoteToFrequency(parameters.note));
  float increment_offset_scale[6];
  for (int p = 0; p < 6; ++p) {
    // The model tracks half the played pitch. This derivative preserves that
    // relationship around the current note without requiring a per-sample
    // logarithm to reconstruct semitone CV from frequency_offset.
    increment_offset_scale[p] = 0.5f * increment[p] / played_root;
  }
  const float noise_clock_offset_scale =
      0.5f * noise_clock_increment / played_root;

  // TIMBRE: cutoff, shared by both filters (digital_oscillator.cc:2480-2481).
  // The SVF runs 2x oversampled (below) at the original OWN 96 kHz operating
  // rate, so the coefficient is computed directly against that rate with
  // the original own 1/8 cap and reads the original own literal 12 kHz ceiling --
  // see cymbal_engine.h RATE. SinPi stands in for sinf, as in
  // kick_engine.cc.
  const float note_index = parameters.timbre * kCymbalToneIndexRange;
  float cutoff_hz = 440.0f * SemitonesToRatio(note_index - 69.0f);
  const float cutoff_cap_hz = kCymbalOversampledRate * kCymbalCutoffCapFraction;
  if (cutoff_hz > cutoff_cap_hz) {
    cutoff_hz = cutoff_cap_hz;
  }
  const float f_norm = cutoff_hz / kCymbalOversampledRate;
  const float f = 2.0f * SinPi(f_norm);

  // TWIST: Resonance, scaling both hardwired damp constants together
  // (cymbal_engine.h TABLES/THE FOURTH MACRO).
  const float resonance_scale = ApplyTwist(
      1.0f, kCymbalResonanceMinScale, kCymbalResonanceMaxScale,
      parameters.twist);
  const float damp_bp = kCymbalDampBandpassStock * resonance_scale;
  const float damp_hp = kCymbalDampHighpassStock * resonance_scale;

  ParameterInterpolator xfade_modulation(&xfade_, parameters.harmonics, size);

  float partial_phase[6];
  for (int p = 0; p < 6; ++p) {
    partial_phase[p] = partial_phase_[p];
  }
  float bp_lp = bp_lp_;
  float bp_bp = bp_bp_;

  float noise_clock[2];
  uint32_t rng_state[2];
  float hp_lp[2];
  float hp_bp[2];
  for (int channel = 0; channel < num_channels; ++channel) {
    noise_clock[channel] = noise_clock_[channel];
    rng_state[channel] = rng_state_[channel];
    hp_lp[channel] = hp_lp_[channel];
    hp_bp[channel] = hp_bp_[channel];
  }

  for (size_t i = 0; i < size; ++i) {
    // 2x oversampled: the SVF coefficient (f, above) targets the original own
    // 96 kHz operating point, so the recursion has to run at that same
    // internal rate to land on the same (f, damp) OPERATING POSITION rather
    // than a stability-forced substitute -- see cymbal_engine.h RATE. Each
    // of the two substeps advances every phase by HALF the per-output-sample
    // increment; the two substeps' filtered outputs are averaged (a plain
    // 2-tap box decimator, a declared deviation from the original -- see the
    // header) into one output-rate sample.
    float hat_noise_sum = 0.0f;
    for (int j = 0; j < 2; ++j) {
      // The six comparator phases, shared by both channels (cymbal_engine.h's
      // stereo note explains why the metallic side is never duplicated).
      for (int p = 0; p < 6; ++p) {
        float sample_increment = increment[p];
        if (parameters.frequency_offset) {
          const float f = increment[p] + parameters.frequency_offset[i] *
              increment_offset_scale[p];
          sample_increment = LEGION_BUILD_EXTENDED_TZFM
              ? TzfmLimit(f, 0.98f) : std::max(0.0f, f);
        }
        partial_phase[p] += sample_increment * 0.5f;
        if (parameters.frequency_offset) partial_phase[p] = TzfmWrap(partial_phase[p]);
        if (partial_phase[p] >= 1.0f) {
          partial_phase[p] -= 1.0f;
        }
      }

      int comparator_sum = 0;
      for (int p = 0; p < 6; ++p) {
        if (partial_phase[p] >= 0.5f) {
          ++comparator_sum;
        }
      }
      // digital_oscillator.cc:2495-2503: sum (0..6), re-centre by -3, scale
      // by 5461/32768.
      const float raw_metallic =
          static_cast<float>(comparator_sum - 3) * kCymbalMetallicScale;

      hat_noise_sum += ChamberlinBandpass(
          &bp_lp, &bp_bp, raw_metallic, f, damp_bp);
    }
    const float hat_noise = hat_noise_sum * 0.5f;

    const float xfade = xfade_modulation.Next();

    for (int channel = 0; channel < num_channels; ++channel) {
      float noise_filtered_sum = 0.0f;
      for (int j = 0; j < 2; ++j) {
        // digital_oscillator.cc:2484-2487: the clock wraps (possibly more
        // than once at very high root notes, hence `while` rather than
        // `if`) and each wrap draws a fresh LCG word.
        float sample_noise_clock_increment = noise_clock_increment;
        if (parameters.frequency_offset) {
          const float f = noise_clock_increment + parameters.frequency_offset[i] *
              noise_clock_offset_scale;
          sample_noise_clock_increment = LEGION_BUILD_EXTENDED_TZFM
              ? TzfmLimit(f, 256.0f) : std::max(0.0f, f);
        }
        if (parameters.frequency_offset) {
          const int ticks = TzfmClock(sample_noise_clock_increment * 0.5f,
              &noise_clock[channel]);
          rng_state[channel] = TzfmLcgAdvance(rng_state[channel], ticks);
        } else
        {
        noise_clock[channel] += sample_noise_clock_increment * 0.5f;
        while (noise_clock[channel] >= 1.0f) {
          noise_clock[channel] -= 1.0f;
          rng_state[channel] = rng_state[channel] * 1664525u + 1013904223u;
        }
        }
        // digital_oscillator.cc:2507: the TOP 16 bits of the LCG word, held
        // between wraps, re-centred and normalized.
        const float raw_noise =
            (static_cast<float>((rng_state[channel] >> 16) & 0xffffu) -
             32768.0f) / 32768.0f;

        noise_filtered_sum += ChamberlinHighpass(
            &hp_lp[channel], &hp_bp[channel], raw_noise * 0.5f, f, damp_hp);
      }
      const float noise_filtered = noise_filtered_sum * 0.5f;

      if (channel == 0) {
        if (stereo) {
          float xfade_left = xfade - kCymbalStereoBlend;
          CONSTRAIN(xfade_left, 0.0f, 1.0f);
          out[i] = hat_noise + (noise_filtered - hat_noise) * xfade_left;
        } else {
          // digital_oscillator.cc:2511, the original own output, verbatim.
          out[i] = hat_noise + (noise_filtered - hat_noise) * xfade;
          // AUX: the complementary crossfade (fold_engine.h's idiom).
          aux[i] = hat_noise + (noise_filtered - hat_noise) * (1.0f - xfade);
        }
      } else {
        float xfade_right = xfade + kCymbalStereoBlend;
        CONSTRAIN(xfade_right, 0.0f, 1.0f);
        aux[i] = hat_noise + (noise_filtered - hat_noise) * xfade_right;
      }
    }
  }

  for (int p = 0; p < 6; ++p) {
    partial_phase_[p] = partial_phase[p];
  }
  bp_lp_ = bp_lp;
  bp_bp_ = bp_bp;
  for (int channel = 0; channel < num_channels; ++channel) {
    noise_clock_[channel] = noise_clock[channel];
    rng_state_[channel] = rng_state[channel];
    hp_lp_[channel] = hp_lp[channel];
    hp_bp_[channel] = hp_bp[channel];
  }
}

}  // namespace legion
