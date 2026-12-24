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
//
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
#include "../util/buffer_allocator.h"
#include "../util/units.h"
#include "../config.h"
#include <algorithm>

// Chord bank shared by several engines.





namespace legion {

const int kChordNumNotes = 4;
const int kChordNumVoices = kChordNumNotes + 1;
// ChordBank::Sort() is a four-input sorting network.
STATIC_ASSERT(kChordNumNotes == 4, chord_bank_sort_is_for_four_notes);

class ChordBank {
 public:
  ChordBank() = default;
  ~ChordBank() { }
  
  void Init(legion_util::BufferAllocator* allocator);
  void Reset();
  
  int ComputeChordInversion(
      float inversion, float* ratios, float* amplitudes);
  
  inline void Sort() {
    for (int i = 0; i < kChordNumNotes; ++i) {
      float r = ratios_[i];
      while (r > 2.0f) {
        r *= 0.5f;
      }
      sorted_ratios_[i] = r;
    }
    // A four-input sorting network. std::sort here went through introsort
    // and insertion sort (with a memmove) on every call, and Helix calls this
    // on every block. The sorted order of four floats is unique, so the result
    // is identical.
    float* s = sorted_ratios_;
    CompareSwap(&s[0], &s[1]);
    CompareSwap(&s[2], &s[3]);
    CompareSwap(&s[0], &s[2]);
    CompareSwap(&s[1], &s[3]);
    CompareSwap(&s[1], &s[2]);
  }
  
  void set_chord(float parameter, uint8_t chord_set_option);

  // Number of chords in a table (an out-of-range option reads table 0, as
  // set_chord does).
  static int table_size(uint8_t chord_set_option);

  // Selects chord `index` of a table directly, for an engine that maps its
  // own control onto the table instead of using set_chord's quantizer.
  void set_chord_index(int index, uint8_t chord_set_option);


  inline int chord_index() const {
    return chord_index_;
  }
  
  inline const float* ratios() const {
    return ratios_;
  }

  inline float ratio(int note) const {
    return ratios_[note];
  }

  // The same tone as written in the table, in semitones above the root.
  float semitones(int note) const;

  inline float sorted_ratio(int note) const {
    return sorted_ratios_[note];
  }
  
  inline int num_notes() const {
    return num_notes_;
  }

 private:
  static inline void CompareSwap(float* a, float* b) {
    if (*b < *a) {
      const float t = *a;
      *a = *b;
      *b = t;
    }
  }

  void UpdateRatios(int chord_index);

  legion_util::HysteresisQuantizer2 chord_index_quantizer_;
  uint8_t chord_set_option_;
  int chord_index_;
  int num_notes_;
  float ratios_[kChordNumNotes];
  float sorted_ratios_[kChordNumNotes];

  DISALLOW_COPY_AND_ASSIGN(ChordBank);
};

}  // namespace legion

// Chords: wavetable and divide-down organ/string machine.



namespace legion {

using namespace legion_util;

#ifndef LEGION_CHORD_CENTS
#define LEGION_CHORD_COUNT 46
#define LEGION_CHORD_TABLE_OFFSETS { 0, 11, 28 }
#define LEGION_CHORD_TABLE_SIZES { 11, 17, 18 }
#define LEGION_CHORD_CENTS { \
  { 0, 1, 1199, 1200 }, { 0, 700, 701, 1200 }, \
  { 0, 500, 700, 1200 }, { 0, 300, 700, 1200 }, \
  { 0, 300, 700, 1000 }, { 0, 300, 1000, 1400 }, \
  { 0, 300, 1000, 1700 }, { 0, 200, 900, 1600 }, \
  { 0, 400, 1100, 1400 }, { 0, 400, 700, 1100 }, \
  { 0, 400, 700, 1200 }, \
  { 0, 1, 1199, 1200 }, { 0, 700, 701, 1200 }, \
  { 0, 300, 700, 1200 }, { 0, 300, 700, 1000 }, \
  { 0, 300, 1000, 1400 }, { 0, 300, 1000, 1700 }, \
  { 0, 400, 700, 1200 }, { 0, 400, 700, 1100 }, \
  { 0, 400, 1100, 1400 }, { 0, 500, 700, 1200 }, \
  { 0, 200, 900, 1600 }, { 0, 400, 700, 900 }, \
  { 0, 700, 1600, 2300 }, { 0, 400, 700, 1000 }, \
  { 0, 700, 1000, 1300 }, { 0, 300, 600, 1000 }, \
  { 0, 300, 600, 900 }, \
  { 500, 1200, 1900, 2600 }, { 1400, 800, 1900, 2400 }, \
  { 1000, 1700, 1900, 2600 }, { 700, 1400, 2200, 2400 }, \
  { 1500, 1000, 1900, 2000 }, { 1200, 1900, 2000, 2700 }, \
  { 800, 1500, 2400, 2600 }, { 1700, 1200, 2000, 2600 }, \
  { 1400, 1700, 2000, 2300 }, { 1100, 1400, 1700, 2000 }, \
  { 700, 1400, 1700, 2300 }, { 400, 700, 1700, 2300 }, \
  { 1200, 700, 1600, 2300 }, { 900, 1200, 1600, 2300 }, \
  { 500, 1200, 1900, 2100 }, { 1400, 900, 1700, 2400 }, \
  { 1100, 500, 1900, 2400 }, { 700, 1400, 1700, 2400 } \
}
#define LEGION_CHORD_ARP_LENGTHS { \
  1, 2, 3, 3, 4, 4, 4, 4, 4, 4, 3, \
  1, 2, 3, 4, 4, 4, 3, 4, 4, 3, 4, 4, 4, 4, 4, 4, 4, \
  3, 4, 4, 4, 4, 3, 4, 3, 4, 4, 4, 4, 3, 3, 3, 4, 4, 4 \
}
#endif

static const uint8_t chord_table_offsets_[3] =
    LEGION_CHORD_TABLE_OFFSETS;
static const uint8_t chord_table_sizes_[3] =
    LEGION_CHORD_TABLE_SIZES;
static const int16_t chord_cents_[LEGION_CHORD_COUNT][kChordNumNotes] =
    LEGION_CHORD_CENTS;
static const uint8_t chord_arp_lengths_[LEGION_CHORD_COUNT] =
    LEGION_CHORD_ARP_LENGTHS;

#define LEGION_CHORD_CENTS_REF chord_cents_
#define LEGION_CHORD_ARP_LENGTHS_REF chord_arp_lengths_
#define LEGION_CHORD_TABLE_OFFSETS_REF chord_table_offsets_
#define LEGION_CHORD_TABLE_SIZES_REF chord_table_sizes_
#define LEGION_CHORD_TABLE_COUNT_REF 3

inline void ChordBank::Init(BufferAllocator* allocator) {
  (void) allocator;
  chord_set_option_ = 0xff;
  chord_index_ = -1;
  num_notes_ = 0;
}

inline void ChordBank::UpdateRatios(int chord_index) {
  chord_index_ = chord_index;
  for (int i = 0; i < kChordNumNotes; ++i) {
    ratios_[i] = SemitonesToRatio(
        static_cast<float>(LEGION_CHORD_CENTS_REF[chord_index][i]) * 0.01f);
  }
  num_notes_ = LEGION_CHORD_ARP_LENGTHS_REF[chord_index];
}

inline float ChordBank::semitones(int note) const {
  return static_cast<float>(LEGION_CHORD_CENTS_REF[chord_index_][note]) * 0.01f;
}

inline void ChordBank::set_chord(float parameter, uint8_t chord_set_option) {
  if (chord_set_option >= LEGION_CHORD_TABLE_COUNT_REF) {
    chord_set_option = 0;
  }
  if (chord_set_option_ != chord_set_option) {
    chord_set_option_ = chord_set_option;
    chord_index_quantizer_.Init(
        LEGION_CHORD_TABLE_SIZES_REF[chord_set_option_], 0.075f, false);
  }
  chord_index_quantizer_.Process(parameter * 1.02f);
  int chord_index = LEGION_CHORD_TABLE_OFFSETS_REF[chord_set_option_] +
      chord_index_quantizer_.quantized_value();
  if (chord_index_ != chord_index) {
    UpdateRatios(chord_index);
  }
}

inline int ChordBank::table_size(uint8_t chord_set_option) {
  if (chord_set_option >= LEGION_CHORD_TABLE_COUNT_REF) {
    chord_set_option = 0;
  }
  return LEGION_CHORD_TABLE_SIZES_REF[chord_set_option];
}

inline void ChordBank::set_chord_index(int index, uint8_t chord_set_option) {
  if (chord_set_option >= LEGION_CHORD_TABLE_COUNT_REF) {
    chord_set_option = 0;
  }
  const int size = LEGION_CHORD_TABLE_SIZES_REF[chord_set_option];
  CONSTRAIN(index, 0, size - 1);
  const int chord_index = LEGION_CHORD_TABLE_OFFSETS_REF[chord_set_option] +
      index;
  if (chord_index_ != chord_index) {
    UpdateRatios(chord_index);
  }
}

inline void ChordBank::Reset() {
  chord_set_option_ = 0xff;
  chord_index_ = -1;
  set_chord(0.0f, 0);
  Sort();
}

inline int ChordBank::ComputeChordInversion(
    float inversion,
    float* ratios,
    float* amplitudes) {
  const float* base_ratio = this->ratios();
  inversion = inversion * float(kChordNumNotes * kChordNumVoices);

  MAKE_INTEGRAL_FRACTIONAL(inversion);
  
  int num_rotations = inversion_integral / kChordNumNotes;
  int rotated_note = inversion_integral % kChordNumNotes;
  
  const float kBaseGain = 0.25f;
  
  int mask = 0;
  
  for (int i = 0; i < kChordNumNotes; ++i) {
    float transposition = 0.25f * static_cast<float>(
        1 << ((kChordNumNotes - 1 + inversion_integral - i) / kChordNumNotes));
    int target_voice = (i - num_rotations + kChordNumVoices) % kChordNumVoices;
    int previous_voice = (target_voice - 1 + kChordNumVoices) % kChordNumVoices;
    
    if (i == rotated_note) {
      ratios[target_voice] = base_ratio[i] * transposition;
      ratios[previous_voice] = ratios[target_voice] * 2.0f;
      amplitudes[previous_voice] = kBaseGain * inversion_fractional;
      amplitudes[target_voice] = kBaseGain * (1.0f - inversion_fractional);
    } else if (i < rotated_note) {
      ratios[previous_voice] = base_ratio[i] * transposition;
      amplitudes[previous_voice] = kBaseGain;
    } else {
      ratios[target_voice] = base_ratio[i] * transposition;
      amplitudes[target_voice] = kBaseGain;
    }
    
    if (i == 0) {
      if (i >= rotated_note) {
        mask |= 1 << target_voice;
      }
      if (i <= rotated_note) {
        mask |= 1 << previous_voice;
      }
    }
  }
  return mask;
}

}  // namespace legion
