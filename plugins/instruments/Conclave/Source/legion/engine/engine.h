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

#include "../dsp.h"
#include "../extended_tzfm.h"
#include "../util/dsp.h"
#include "../util/units.h"
#include "../util/buffer_allocator.h"
#include "../config.h"

// Base class for all engines.




// alt firmware: the stereo aux-output render path (OUT/AUX as a true L/R pair)
// is gated PER ENGINE at compile time. Each stereo-capable engine guards its
// stereo render with `if (LEGION_STEREO_<X> && parameters.stereo)` and reports
// `stereo_capable() { return LEGION_STEREO_<X>; }`; when a flag is 0 that
// engine's stereo code is dead-stripped and the voice never routes stereo to
// it. Every flag defaults to 1 (host tests / local / stock builds carry all of
// it); the hosted builder passes -DLEGION_STEREO_<X>=0 per object for the
// engines a recipe leaves in mono. The exception is the engines whose stereo
// used to be their fixed MAIN/AUX pair (the last block of stereo_config.h):
// they always report stereo_capable(), and with the flag at 0 they render that
// old pair instead of their stereo image.





// A host with a separate AUX output beside a stereo L/R pair can ask a stereo render for the engine's MONO-mode
// AUX signal as a third stream: EngineParameters::mono_aux. the original itself has
// two outputs and never asks, so it defaults off and every engine's branch
// compiles away; hosts that want the stream define it to 1.


namespace legion {

inline float NoteToFrequency(float midi_note) {
  midi_note -= 9.0f;
  CONSTRAIN(midi_note, -128.0f, 127.0f);
  return a0 * 0.25f * legion_util::SemitonesToRatio(midi_note);
}

// Bare-metal inverse of NoteToFrequency's ratio step. This avoids libm's
// log2f (and its __errno dependency) in engines whose existing renderer accepts
// pitch as MIDI notes rather than normalized oscillator increments. The
// approximation is accurate to roughly 0.002 semitones over the positive
// frequency ratios used by Fast exponential FM.
inline float FrequencyRatioToSemitones(float ratio) {
  union { float f; uint32_t i; } value = { ratio };
  const float exponent =
      static_cast<float>((value.i >> 23) & 0xffu) - 127.0f;
  value.i = (value.i & 0x007fffffu) | 0x3f800000u;
  const float mantissa = value.f;
  // The polynomial approximates ln(m), so convert only its mantissa term to
  // base 2; the extracted exponent is already in octaves.
  const float log2_ratio = exponent + 1.44269504089f *
      (-1.7417939f + (2.8212026f + (-1.4699568f
      + (0.44717955f - 0.056570851f * mantissa) * mantissa)
      * mantissa) * mantissa);
  return 12.0f * log2_ratio;
}

inline float NoteWithFrequencyOffset(
    float note,
    float base_frequency,
    float frequency_offset) {
  float frequency = base_frequency + frequency_offset;
  if (frequency < 1.0e-7f) {
    frequency = 1.0e-7f;
  }
  return note + FrequencyRatioToSemitones(frequency / base_frequency);
}

// Expands TWIST, the fourth macro, around an engine's stock value. The
// midpoint is exactly neutral, while the two halves interpolate toward useful
// extremes.
inline float ApplyTwist(
    float stock_value,
    float minimum_value,
    float maximum_value,
    float twist) {
  const float amount = twist * 2.0f;
  return twist < 0.5f
      ? minimum_value + (stock_value - minimum_value) * amount
      : stock_value + (maximum_value - stock_value) * (amount - 1.0f);
}

// Deprecated: ApplyTwist's name before 2026-12-11, kept so engines written
// against it still compile. New code should call ApplyTwist.
inline float ApplyMacro(
    float stock_value,
    float minimum_value,
    float maximum_value,
    float twist) {
  return ApplyTwist(stock_value, minimum_value, maximum_value, twist);
}

enum TriggerState {
  TRIGGER_LOW = 0,
  TRIGGER_RISING_EDGE = 1,
  TRIGGER_UNPATCHED = 2,
  TRIGGER_HIGH = 4,
};

struct EngineParameters {
  EngineParameters()
      : articulation_envelope(0.0f),
        articulation_envelope_active(false),
        frequency_offset_is_linear(true),
        frequency_offset(NULL),
        stereo(false),
        aux_discarded(false) { }

  int trigger;
  float note;
  float timbre;
  float morph;
  float harmonics;
  float accent;

  // TWIST, the optional fourth synthesis macro. In the alt firmware this is
  // controlled by the frequency knob while pitch is locked and option 3 is
  // selected.
  //
  // Named `macro` before 2026-12-11. Engines that still read `macro` compile:
  // the SDK, the VCV lab and the firmware makefile all build with
  // -Dmacro=twist (see LEGACY_MACRO_ALIAS_DEFINE in legion_lab.py). The alias
  // is lexical on purpose; an anonymous union changed arm-gcc's code
  // generation and cost the firmware flash.
  float twist;

  // A model-aware articulation signal used by physical models that can accept
  // continuously varying excitation. Most engines deliberately ignore it and
  // retain the normal post-engine LPG or their own native envelope.
  float articulation_envelope;
  bool articulation_envelope_active;

  // alt firmware
  uint8_t chord_set_option;


  // Optional per-sample absolute frequency offsets, in cycles per sample.
  // Signed values implement linear TZFM; the same path carries audio-rate
  // exponential FM after Voice evaluates its pitch law. When neither
  // experimental FM option is compiled, this wrapper is a compile-time null
  // pointer. That lets every engine's optional branch disappear under -Os
  // instead of charging ordinary palettes for unreachable audio-rate code.
  // Hosts set false for exponential FM; direct signed-DSP callers default true.
  bool frequency_offset_is_linear;
  bool extended_tzfm_active() const {
    return frequency_offset && frequency_offset_is_linear;
  }
  class FrequencyOffset {
   public:
    FrequencyOffset(const float* data = NULL) : data_(data) { }
    inline FrequencyOffset& operator=(const float* data) {
      data_ = data;
      return *this;
    }
    inline operator const float*() const { return data_; }
    inline float operator[](size_t index) const { return data_[index]; }

   private:
    const float* data_;
  } frequency_offset;
  // alt firmware: when true, the voice requests a true stereo render — OUT
  // becomes the left channel and AUX the right channel. The voice only sets
  // this for engines reporting stereo_capable(); an engine that ignores the
  // flag keeps producing its regular out/aux pair. An engine built with its
  // LEGION_STEREO_<X> flag off reports stereo_capable() == false, so the voice
  // never sets this true for it and its stereo branch is dead-stripped.
  bool stereo;
  // True when the voice will overwrite AUX with its suboscillator, so
  // anything the engine writes there is thrown away. An engine may then skip
  // work whose only product is AUX; it must still write OUT exactly as it
  // otherwise would. Engines that ignore the flag lose nothing.
  bool aux_discarded;
  // Optional third stream for a stereo render. When `stereo` is true AND this
  // is non-null, the engine writes here the signal it would have written to
  // AUX in a mono render, so a host with L, R and AUX outputs keeps AUX
  // meaning the same thing whatever the R jack does. Engines that do not
  // support it leave it untouched; a host must check mono_aux_capable().
  // Without LEGION_BUILD_MONO_AUX this reads as a compile-time null pointer,
  // so every `if (parameters.mono_aux)` branch is dead-stripped.
  class MonoAux {
   public:
    MonoAux(float* data = NULL) { (void) data; }
    inline MonoAux& operator=(float* data) {
      (void) data;
      return *this;
    }
    inline operator float*() const { return NULL; }
  } mono_aux;
};

// Equal-power gains for one component of a stereo render.
// position 0.0 = hard left, 0.5 = center, 1.0 = hard right.
// legion_util::Sqrt compiles to a bare VSQRT: the firmware links no libm sqrtf.
inline void StereoPanGains(float position, float* left, float* right) {
  CONSTRAIN(position, 0.0f, 1.0f);
  *left = legion_util::Sqrt(1.0f - position);
  *right = legion_util::Sqrt(position);
}

// Short Schroeder all-pass for stereo paths where a second synthesis pass
// would exceed the audio deadline. Magnitude is preserved while phase is
// rotated by a frequency-dependent amount.
template<size_t delay>
class StereoPhaseAllpass {
 public:
  void Init() {
    index_ = 0;
    for (size_t i = 0; i < delay; ++i) {
      buffer_[i] = 0.0f;
    }
  }

  inline float Process(float input) {
    const float coefficient = 0.62f;
    const float delayed = buffer_[index_];
    const float output = delayed - coefficient * input;
    buffer_[index_] = input + coefficient * output;
    if (++index_ >= delay) {
      index_ = 0;
    }
    return output;
  }

 private:
  float buffer_[delay];
  size_t index_;
};

struct PostProcessingSettings {
  // A negative value indicates that a limiter must be used.
  float out_gain;
  float aux_gain;
  
  // When this flag is set to true, the engine declares that it will 
  // render a signal that already has an envelope (eg: modal drum, 808 kick).
  // By reporting this information, the synthesis voice upstream will
  // bypass the internal envelope/LPG.
  //
  // This parameter can be changed on a per-call basis when calling Render()
  // This is used by the speech synthesis engine, which renders either
  // a continuous vowel sound (which needs to be enveloped by the LPG)
  // or a word/sentence (which is already enveloped).
  bool already_enveloped;
  // Where TWIST rests while no knob is assigned to it. Most engines keep their
  // original sound at the midpoint, the default. One whose TWIST starts from
  // the original and only adds to it sets 0 in its Init, so that the original
  // is what plays until the player asks for more.
  float resting_twist;
};

class Engine {
 public:
  Engine() = default;
  ~Engine() { }
  virtual void Init(legion_util::BufferAllocator* allocator) = 0;
  virtual void Reset() = 0;
  virtual void LoadUserData(const uint8_t* user_data) = 0;
  // alt firmware: length-aware variant for variable-length user banks. `length`
  // is the number of VALID packed bytes the caller baked (e.g. a short FM bank
  // of n patches is n * fm::Patch::SYX_SIZE). The base default ignores it and
  // forwards to the fixed-size version, so the many engines that don't carry a
  // bank need no change; only SixOpEngine overrides this to size its patch bank
  // (and its Harmonics quantizer) to the real count. Called through an Engine*,
  // so name lookup resolves both overloads on the base type — a derived class
  // that overrides only the single-argument version still dispatches here.
  virtual void LoadUserData(const uint8_t* user_data, size_t length) {
    (void) length;
    LoadUserData(user_data);
  }
  virtual void Render(
      const EngineParameters& parameters,
      float* out,
      float* aux,
      size_t size,
      bool* already_enveloped) = 0;
  // alt firmware: an engine that honours EngineParameters::stereo (rendering
  // OUT as the left channel and AUX as the right channel) reports it here, so
  // that the voice post-processes both channels symmetrically. Engines that
  // keep the default also keep their regular aux in stereo mode.
  virtual bool stereo_capable() const { return false; }
  // Engines returning true consume EngineParameters::frequency_offset as signed,
  // audio-rate frequency offsets and must preserve negative increments.
  virtual bool linear_tzfm_capable() const {
    return false;
  }
  // Audio-rate acquisition adds work before Render(), and some engines have no
  // callback headroom left. Opt in separately so Fast FM can fall back safely
  // without removing their control-rate TZFM support.
  virtual bool fast_fm_capable() const {
    return false;
  }
  PostProcessingSettings post_processing_settings;
  const float* excite = nullptr;    // Conclave: tie Excite, a force into the string or body, one value a sample; or null
};

// Give every engine useful sync behavior without making the
// highest-cost engines render once for EVERY edge in an audio callback.
//
// Native engines consume the full sample mask. The fallback honors the first
// edge exactly, renders the block in at most two pieces, calls the engine's
// light-weight HardSync hook, and injects a trigger rising edge for engines
// whose existing strike/reset behavior is their most meaningful sync action.
// Additional edges in the same callback are intentionally dropped; this caps
// fallback setup cost and makes the distinction easy to measure/audition.
inline void RenderEngineWithHardSync(
    Engine* engine,
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  engine->Render(parameters, out, aux, size, already_enveloped);
}

template<int max_size>
class EngineRegistry {
 public:
  EngineRegistry() = default;
  ~EngineRegistry() { }
  
  void Init() {
    num_engines_ = 0;
  }

  inline Engine* get(int index) {
    return engine_[index];
  }
  
  void RegisterInstance(
      Engine* instance,
      bool already_enveloped,
      float out_gain,
      float aux_gain) {
    if (num_engines_ >= max_size) {
      return;
    }
    engine_[num_engines_] = instance;
    PostProcessingSettings* s = &instance->post_processing_settings;
    s->already_enveloped = already_enveloped;
    s->out_gain = out_gain;
    s->aux_gain = aux_gain;
    s->resting_twist = 0.5f;
    ++num_engines_;
  }
  
  inline int size() const { return num_engines_; }

 private:
  Engine* engine_[max_size];
  int num_engines_;
};

}  // namespace legion
