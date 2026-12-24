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

#include "../util/hysteresis_quantizer.h"
#include "engine.h"
#include "../speech/naive_speech_synth.h"
#include "../speech/sam_speech_synth.h"
#include "../config.h"

// Various flavours of speech synthesis.
// OUT: the selected voice model (formant or phoneme), mixed with the secondary
// formant path by TWIST (voice amount / spectral sharpening). AUX: the
// secondary path. In stereo mode, OUT/AUX become L/R: the final TWIST mix is
// replaced by a gentle equal-power pan of the two existing paths -- the voice
// slightly left, the secondary formant path slightly right -- so the same
// utterance widens across both channels. The model selection is unchanged.




namespace legion {

class SpeechEngine : public Engine {
 public:
  SpeechEngine() = default;
  ~SpeechEngine() { }
  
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

  inline void set_prosody_amount(float prosody_amount) {
    prosody_amount_ = prosody_amount;
  }
  
  inline void set_speed(float speed) {
    speed_ = speed;
  }

 private:
  
  NaiveSpeechSynth naive_speech_synth_;
  SAMSpeechSynth sam_speech_synth_;
  
  
  float* temp_buffer_[2];
  float prosody_amount_;
  float speed_;
  float post_filter_;
  
  DISALLOW_COPY_AND_ASSIGN(SpeechEngine);
};

}  // namespace legion

// Various flavours of speech synthesis.



namespace legion {

using namespace std;
using namespace legion_util;

inline void SpeechEngine::Init(BufferAllocator* allocator) {
  sam_speech_synth_.Init();
  naive_speech_synth_.Init();
  
  temp_buffer_[0] = allocator->Allocate<float>(kMaxBlockSize);
  temp_buffer_[1] = allocator->Allocate<float>(kMaxBlockSize);
  
  prosody_amount_ = 0.0f;
  speed_ = 0.0f;
  post_filter_ = 0.0f;
}

inline void SpeechEngine::Reset() {
  post_filter_ = 0.0f;
}

inline void SpeechEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  const float* signed_fm = parameters.extended_tzfm_active()
      ? static_cast<const float*>(parameters.frequency_offset) : NULL;
  if (parameters.frequency_offset && !parameters.extended_tzfm_active()) {
    EngineParameters sample_parameters = parameters;
    sample_parameters.frequency_offset = NULL;
    const float base_frequency = NoteToFrequency(parameters.note);
    for (size_t i = 0; i < size; ++i) {
      sample_parameters.note = NoteWithFrequencyOffset(
          parameters.note, base_frequency, parameters.frequency_offset[i]);
      sample_parameters.trigger = i == 0
          ? parameters.trigger
          : parameters.trigger & ~TRIGGER_RISING_EDGE;
      Render(
          sample_parameters, out + i, aux + i, 1, already_enveloped);
    }
    return;
  }
  const float f0 = NoteToFrequency(parameters.note);
  
  // Conclave: only the two synthetic models; the ones made from encoded recordings are left out.
  *already_enveloped = false;
  {
    float blend = parameters.harmonics;
    {
      naive_speech_synth_.Render(
          parameters.trigger == TRIGGER_RISING_EDGE,
          f0,
          parameters.morph,
          parameters.timbre,
          temp_buffer_[0],
          aux,
          out,
          size
        , signed_fm
        );
    }
  
    sam_speech_synth_.Render(
        parameters.trigger == TRIGGER_RISING_EDGE,
        f0,
        parameters.morph,
        parameters.timbre,
        temp_buffer_[0],
        temp_buffer_[1],
        size
        , signed_fm
        );
    
    blend *= blend * (3.0f - 2.0f * blend);
    blend *= blend * (3.0f - 2.0f * blend);
    for (size_t i = 0; i < size; ++i) {
      aux[i] += (temp_buffer_[0][i] - aux[i]) * blend;
      out[i] += (temp_buffer_[1][i] - out[i]) * blend;
    }
  }

  if ((kStereoPair)) {
    // OUT/AUX become L/R: replace the TWIST mix with a gentle equal-power pan
    // of the two existing paths so both are audible as a widened voice. The
    // voice path leans slightly left, the secondary formant path slightly
    // right; both appear on both channels, so a mono sum does not cancel.
    float voice_l, voice_r, secondary_l, secondary_r;
    StereoPanGains(0.4f, &voice_l, &voice_r);
    StereoPanGains(0.6f, &secondary_l, &secondary_r);
    for (size_t i = 0; i < size; ++i) {
      const float voice = out[i];
      const float secondary = aux[i];
      out[i] = voice * voice_l + secondary * secondary_l;
      aux[i] = voice * voice_r + secondary * secondary_r;
    }
  } else {
    const float voice_amount = parameters.twist * 2.0f;
    const float spectral_sharpening = (parameters.twist - 0.5f) * 5.0f;
    for (size_t i = 0; i < size; ++i) {
      const float voice = out[i];
      ONE_POLE(post_filter_, voice, 0.12f);
      if (parameters.twist < 0.5f) {
        out[i] = aux[i] + (out[i] - aux[i]) * voice_amount;
      } else {
        out[i] = voice + (voice - post_filter_) * spectral_sharpening;
      }
    }
  }
}

}  // namespace legion
