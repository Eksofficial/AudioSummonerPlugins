#pragma once

// Copyright 2021 Emilie Gillet.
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

#include "../util/hysteresis_quantizer.h"
#include "../engine/engine.h"
#include "../fm/algorithms.h"
#include "../fm/lfo.h"
#include "../fm/voice.h"
#include "../fm/patch.h"
#include "../fm/own_patches.h"
#include "../config.h"
#include "../resources.h"
#include <algorithm>

// 6-operator FM synth.
// OUT, AUX: both carry the mix of the two voices. In stereo mode, OUT/AUX
// become left/right: triggered notes alternate between the two sides as the
// round-robin allocator swaps voices, while a free-running drone (a single
// sustained voice) stays centred.




namespace legion {

const int kNumSixOpVoices = 2;

class FMVoice {
 public:
  FMVoice() = default;
  ~FMVoice() { }
  
  void Init(fm::Algorithms<6>* algorithms, float sample_rate);
  void LoadPatch(const fm::Patch* patch);
  void Render(float* buffer, size_t size);
  void RenderSigned(float* buffer, float offset) {
    if (!patch_) return;
    voice_.set_frequency_offset(offset);
    voice_.Render(parameters_, buffer, 1);
    voice_.set_frequency_offset(0.0f);
  }
  void set_carrier_timbre_enabled(bool enabled) {
    voice_.set_carrier_timbre_enabled(enabled);
  }
  
  inline void UnloadPatch() {
    patch_ = NULL;
  }
  
  inline const fm::Patch* patch() const {
    return patch_;
  }

  inline bool audible(float threshold) const {
    return patch_ && voice_.audible(threshold);
  }
  
  inline fm::Voice<6>::Parameters* mutable_parameters() {
    return &parameters_;
  }
  
  inline fm::Lfo* mutable_lfo() {
    return &lfo_;
  }
  inline const fm::Lfo& lfo() const {
    return lfo_;
  }
  
  inline void set_modulations(const fm::Lfo& lfo) {
    parameters_.pitch_mod = lfo.pitch_mod();
    parameters_.amp_mod = lfo.amp_mod();
  }
  
 private:
  const fm::Patch* patch_;

  fm::Lfo lfo_;
  fm::Voice<6> voice_;
  fm::Voice<6>::Parameters parameters_;
  
  DISALLOW_COPY_AND_ASSIGN(FMVoice);
};

class SixOpEngine : public Engine {
 public:
  SixOpEngine() = default;
  ~SixOpEngine() { }
  
  virtual void Init(legion_util::BufferAllocator* allocator);
  virtual void Reset();
  virtual void LoadUserData(const uint8_t* user_data);
  // Variable-length bank: `length` bytes hold length / SYX_SIZE patches (1..32).
  // The Harmonics quantizer is re-sized to that count, so the dial sweeps only
  // the patches actually present — no need to zone-fill a short bank to 32.
  virtual void LoadUserData(const uint8_t* user_data, size_t length);
  virtual void Render(const EngineParameters& parameters,
      float* out,
      float* aux,
      size_t size,
      bool* already_enveloped);
  virtual bool stereo_capable() const { return kStereoPair; }

  void LoadBank(int bank);
  void set_carrier_timbre_enabled(bool enabled) {
    for (int i = 0; i < kNumSixOpVoices; ++i) {
      voice_[i].set_carrier_timbre_enabled(enabled);
    }
  }
  
  // Qualified separately from the original catalog's CPU policy.
  virtual bool linear_tzfm_capable() const { return true; }

 private:
#define SIX_OP_RENDER_ATTRIBUTES 
  void SIX_OP_RENDER_ATTRIBUTES RenderMonoOutput(
      float gain,
      float twist,
      float* out,
      float* aux,
      size_t size);
#undef SIX_OP_RENDER_ATTRIBUTES
  legion_util::HysteresisQuantizer2 patch_index_quantizer_;
  fm::Algorithms<6> algorithms_;
  const fm::Patch* patches_;
  int num_patches_;
  FMVoice voice_[kNumSixOpVoices];
  float* temp_buffer_;
  float* acc_buffer_;
  float post_filter_;
  float post_filter_right_;
  int active_voice_;
  int rendered_voice_;
  
  DISALLOW_COPY_AND_ASSIGN(SixOpEngine);
};

}  // namespace legion

// 6-operator FM synth.




namespace legion {

using namespace fm;
using namespace std;
using namespace legion_util;

inline void FMVoice::Init(fm::Algorithms<6>* algorithms, float sample_rate) {
  voice_.Init(algorithms, sample_rate);
  lfo_.Init(sample_rate);
  
  parameters_.sustain = false;
  parameters_.gate = false;
  parameters_.note = 48.0f;
  parameters_.velocity = 0.5f;
  parameters_.brightness = 0.5f;
  parameters_.envelope_control = 0.5f;
  parameters_.pitch_mod = 0.0f;
  parameters_.amp_mod = 0.0f;
  parameters_.modulator_detune = 0.0f;
  
  patch_ = NULL;
}

inline void FMVoice::Render(float* buffer, size_t size) {
  if (!patch_) {
    return;
  }
  voice_.Render(parameters_, buffer, size);
}

inline void FMVoice::LoadPatch(const fm::Patch* patch) {
  if (patch == patch_) {
    return;
  }
  patch_ = patch;
  voice_.SetPatch(patch_);
  lfo_.Set(patch_->modulations);
}

const int kNumPatchesPerBank = 32;

// All Six-Op pan positions are fixed. Keeping their equal-power gains as
// float constants removes four VSQRTs from every audio block without changing
// the panning law or its rounded float results.
const float kSixOpCenterPan = 0.707106781f;  // sqrt(0.5)
const float kSixOpPanLeft[kNumSixOpVoices] = {
  0.894427191f,  // sqrt(0.8)
  0.447213595f,  // sqrt(0.2)
};
const float kSixOpPanRight[kNumSixOpVoices] = {
  0.447213595f,  // sqrt(0.2)
  0.894427191f,  // sqrt(0.8)
};
const float kSixOpTailThreshold = 0.00001f;  // -100 dB carrier amplitude

// GCC 4.8 expands SoftClip's rational limiter at every call site under -O2.
// Six-op keeps separate dark/neutral/drive loops so it can avoid expensive work
// in each hot path, but inlining the same transfer function into all three mono
// loops costs several kilobytes of flash. Keep one shared copy;
// the call overhead is tiny beside the floating-point divide inside SoftClip.
static float SixOpSoftClip(float sample) {
  return SoftClip(sample);
}

inline void SixOpEngine::RenderMonoOutput(
    float gain,
    float twist,
    float* out,
    float* aux,
    size_t size) {
  const float darkness = (0.5f - twist) * 2.0f;
  const float coefficient = 1.0f - darkness * 0.92f;
  const float saturation = (twist - 0.5f) * 2.0f;
  if (twist < 0.5f) {
    for (size_t i = 0; i < size; ++i) {
      float sample = SixOpSoftClip(temp_buffer_[i] * gain);
      ONE_POLE(post_filter_, sample, coefficient);
      sample = post_filter_;
      aux[i] = out[i] = sample;
    }
  } else if (twist > 0.5f) {
    for (size_t i = 0; i < size; ++i) {
      float sample = SixOpSoftClip(temp_buffer_[i] * gain);
      post_filter_ = sample;
      sample += (SoftLimit(sample * 3.0f) - sample) * saturation;
      aux[i] = out[i] = sample;
    }
  } else {
    for (size_t i = 0; i < size; ++i) {
      const float sample = SixOpSoftClip(temp_buffer_[i] * gain);
      post_filter_ = sample;
      aux[i] = out[i] = sample;
    }
  }
}

inline void SixOpEngine::Init(BufferAllocator* allocator) {
  patch_index_quantizer_.Init(32, 0.005f, false);

  algorithms_.Init();
  for (int i = 0; i < kNumSixOpVoices; ++i) {
    voice_[i].Init(&algorithms_, kCorrectedSampleRate);
  }
  temp_buffer_ = allocator->Allocate<float>(kMaxBlockSize * 4);
  acc_buffer_ = allocator->Allocate<float>(kMaxBlockSize * kNumSixOpVoices);
  patches_ = fm::OwnPatches();
  num_patches_ = kNumPatchesPerBank;

  post_filter_ = 0.0f;
  post_filter_right_ = 0.0f;
  active_voice_ = kNumSixOpVoices - 1;
  rendered_voice_ = 0;
}

inline void SixOpEngine::Reset() {
  post_filter_ = 0.0f;
  post_filter_right_ = 0.0f;
}

inline void SixOpEngine::LoadUserData(const uint8_t* user_data) {
  LoadUserData(user_data, kNumPatchesPerBank * fm::Patch::SYX_SIZE);
}

inline void SixOpEngine::LoadUserData(const uint8_t* user_data, size_t length) {
  (void) user_data; (void) length;    // Conclave: always its own sounds (own_patches.h)
  for (int i = 0; i < kNumSixOpVoices; ++i) {
    voice_[i].UnloadPatch();
  }
}

inline void SixOpEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  int patch_index = patch_index_quantizer_.Process(
      parameters.harmonics * 1.02f);
  const float modulator_detune = 24.0f * (parameters.twist - 0.5f);
  
  if (parameters.trigger & TRIGGER_UNPATCHED) {
    const float t = parameters.morph;
    voice_[0].mutable_lfo()->Scrub(2.0f * kCorrectedSampleRate * t);

    // A free-running drone has exactly one sustained voice. Keeping the second
    // voice loaded and advancing its silent envelopes wasted half of the FM
    // render budget, which is enough to overrun on expensive DX7 algorithms.
    voice_[0].LoadPatch(&patches_[patch_index]);
    Voice<6>::Parameters* p = voice_[0].mutable_parameters();
    p->sustain = true;
    p->gate = false;
    p->note = parameters.note;
    p->velocity = parameters.accent;
    p->brightness = parameters.timbre;
    p->envelope_control = t;
    p->modulator_detune = modulator_detune;
    voice_[0].set_modulations(voice_[0].lfo());
    voice_[1].UnloadPatch();
  } else {
    if (parameters.trigger & TRIGGER_RISING_EDGE) {
      active_voice_ = (active_voice_ + 1) % kNumSixOpVoices;
      voice_[active_voice_].LoadPatch(&patches_[patch_index]);
      voice_[active_voice_].mutable_lfo()->Reset();
    }
    Voice<6>::Parameters* p = voice_[active_voice_].mutable_parameters();
    p->note = parameters.note;
    p->velocity = parameters.accent;
    p->envelope_control = parameters.morph;
    voice_[active_voice_].mutable_lfo()->Step(float(size));
    
    for (int i = 0; i < kNumSixOpVoices; ++i) {
      Voice<6>::Parameters* p = voice_[i].mutable_parameters();
      p->brightness = parameters.timbre;
      p->modulator_detune = modulator_detune;
      p->sustain = false;
      p->gate = (parameters.trigger & TRIGGER_HIGH) && (i == active_voice_);
      if (voice_[i].patch() != voice_[active_voice_].patch()) {
        voice_[i].mutable_lfo()->Step(float(size));
        voice_[i].set_modulations(voice_[i].lfo());
      } else {
        voice_[i].set_modulations(voice_[active_voice_].lfo());
      }
    }
  }

  if (parameters.frequency_offset) {
    // Render both live voices at the CURRENT sample. The original staggered
    // two-block renderer cannot consume a waveform that changes each sample.
    const bool drone = parameters.trigger & TRIGGER_UNPATCHED;
    const bool stereo = kStereoPair;
    const float darkness = (0.5f - parameters.twist) * 2.0f;
    const float coefficient = 1.0f - darkness * 0.92f;
    for (size_t s = 0; s < size; ++s) {
      float left = 0.0f, right = 0.0f;
      for (int v = 0; v < (drone ? 1 : kNumSixOpVoices); ++v) {
        float sample[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        voice_[v].RenderSigned(sample, parameters.frequency_offset[s]);
        const float l = !stereo ? 1.0f : drone ? kSixOpCenterPan : kSixOpPanLeft[v];
        const float r = !stereo ? 1.0f : drone ? kSixOpCenterPan : kSixOpPanRight[v];
        left += sample[0] * l * 0.25f;
        right += sample[0] * r * 0.25f;
      }
      left = SixOpSoftClip(left);
      right = SixOpSoftClip(right);
      if (parameters.twist < 0.5f) {
        ONE_POLE(post_filter_, left, coefficient);
        ONE_POLE(post_filter_right_, right, coefficient);
        left = post_filter_; right = post_filter_right_;
      } else {
        post_filter_ = left; post_filter_right_ = right;
        if ((!stereo || drone) && parameters.twist > 0.5f) {
          const float drive = (parameters.twist - 0.5f) * 2.0f;
          left += (SoftLimit(left * 3.0f) - left) * drive;
          right += (SoftLimit(right * 3.0f) - right) * drive;
        }
      }
      out[s] = left; aux[s] = right;
    }
    fill(acc_buffer_, acc_buffer_ + kMaxBlockSize * kNumSixOpVoices, 0.0f);
    return;
  }
  if (parameters.trigger & TRIGGER_UNPATCHED) {
    // Render the single sustained voice at the native block size. The old
    // staggered path rendered 2 * size samples every other block while also
    // spending the intervening block rendering a silent voice. This produces
    // the same continuous oscillator stream without the silent work.
    fill(&temp_buffer_[0], &temp_buffer_[size], 0.0f);
    voice_[0].Render(temp_buffer_, size);
    fill(&acc_buffer_[0], &acc_buffer_[(kNumSixOpVoices - 1) * size], 0.0f);
    rendered_voice_ = 0;

    const float output_gain = 0.25f *
        ((kStereoPair)
            ? kSixOpCenterPan
            : 1.0f);
    RenderMonoOutput(output_gain, parameters.twist, out, aux, size);
    post_filter_right_ = post_filter_;
  } else if ((kStereoPair)) {
    // Staggered rendering, split by voice: the accumulation buffer always
    // holds the tail of the single voice rendered on the previous block, so
    // per-voice pan gains can be applied when the two halves are combined.
    const int previous_voice = rendered_voice_;
    fill(&temp_buffer_[0], &temp_buffer_[kNumSixOpVoices * size], 0.0f);
    rendered_voice_ = (rendered_voice_ + 1) % kNumSixOpVoices;
    voice_[rendered_voice_].Render(temp_buffer_, size * kNumSixOpVoices);

    // The unpatched drone returned through the dedicated centred path above.
    // Triggered notes use round-robin allocation and alternate sides.
    const float previous_left_gain =
        kSixOpPanLeft[previous_voice] * 0.25f;
    const float previous_right_gain =
        kSixOpPanRight[previous_voice] * 0.25f;
    const float current_left_gain =
        kSixOpPanLeft[rendered_voice_] * 0.25f;
    const float current_right_gain =
        kSixOpPanRight[rendered_voice_] * 0.25f;
    const float twist = parameters.twist;
    const float darkness = (0.5f - twist) * 2.0f;
    const float coefficient = 1.0f - darkness * 0.92f;
    if (twist < 0.5f) {
      for (size_t i = 0; i < size; ++i) {
        const float previous = acc_buffer_[i];
        const float current = temp_buffer_[i];
        float left = SoftClip(
            previous * previous_left_gain + current * current_left_gain);
        float right = SoftClip(
            previous * previous_right_gain + current * current_right_gain);
        ONE_POLE(post_filter_, left, coefficient);
        left = post_filter_;
        ONE_POLE(post_filter_right_, right, coefficient);
        right = post_filter_right_;
        out[i] = left;
        aux[i] = right;
      }
    } else {
      // The extra high-TWIST drive costs two rational divides per sample. That
      // is safe for one free-running voice, but pushes expensive two-voice FM
      // algorithms over the deadline in triggered stereo mode. Keep TWIST's
      // network detune here and reserve the added drive for mono and the
      // dedicated single-voice drone path.
      float last_left = post_filter_;
      float last_right = post_filter_right_;
      for (size_t i = 0; i < size; ++i) {
        const float previous = acc_buffer_[i];
        const float current = temp_buffer_[i];
        const float left = SoftClip(
            previous * previous_left_gain + current * current_left_gain);
        const float right = SoftClip(
            previous * previous_right_gain + current * current_right_gain);
        last_left = left;
        last_right = right;
        out[i] = left;
        aux[i] = right;
      }
      post_filter_ = last_left;
      post_filter_right_ = last_right;
    }
    // std::copy lowers to a generic memmove in GCC 4.8.3. This fixed, small
    // transfer is cheaper as a plain loop and has identical copy semantics
    // because these buffers never overlap.
    for (size_t i = 0; i < (kNumSixOpVoices - 1) * size; ++i) {
      acc_buffer_[i] = temp_buffer_[size + i];
    }
    // Once a released voice's carriers are below -100 dB, its continued FM
    // render is inaudible but can consume nearly half the callback budget.
    // Unload only the older voice; the active note and real release overlap are
    // preserved until that threshold is actually crossed.
    if (rendered_voice_ != active_voice_ &&
        !voice_[rendered_voice_].audible(kSixOpTailThreshold)) {
      voice_[rendered_voice_].UnloadPatch();
    }
  } else {
    // Staggered rendering.
    for (size_t i = 0; i < (kNumSixOpVoices - 1) * size; ++i) {
      temp_buffer_[i] = acc_buffer_[i];
    }
    fill(
        &temp_buffer_[(kNumSixOpVoices - 1) * size],
        &temp_buffer_[kNumSixOpVoices * size],
        0.0f);
    rendered_voice_ = (rendered_voice_ + 1) % kNumSixOpVoices;
    voice_[rendered_voice_].Render(temp_buffer_, size * kNumSixOpVoices);

    RenderMonoOutput(0.25f, parameters.twist, out, aux, size);
    for (size_t i = 0; i < (kNumSixOpVoices - 1) * size; ++i) {
      acc_buffer_[i] = temp_buffer_[size + i];
    }
  }
}

}  // namespace legion
