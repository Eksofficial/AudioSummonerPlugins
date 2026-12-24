#pragma once

// Copyright 2026 Rubato Audio.
// SPDX-License-Identifier: MIT
// Changed for Conclave: joined into one header, conditions resolved, brand names in comments removed.

#include "config.h"
#include "resources.h"
#include <stddef.h>
#include <stdint.h>

namespace legion {

const size_t kIntegratedWavetableSize = 128;
const size_t kIntegratedWavetableStride = kIntegratedWavetableSize + 4;

// Keep the three stock banks in separate linker sections. Generated Palette
// configurations can therefore retain exactly the factory banks still named by
// Wavetable, Wave Terrain, Chords, or the original-derived wavetable models.
inline const int16_t* FactoryIntegratedWavetableBank(int bank) {
  switch (bank) {
    case 0:
      return wav_integrated_waves_1;
    case 1:
      return wav_integrated_waves_2;
    case 2:
      return wav_integrated_waves_3;
    default:
      return NULL;
  }
}

inline const int16_t* FactoryIntegratedWavetable(int bank, int frame) {
  const int16_t* data = FactoryIntegratedWavetableBank(bank);
  return data ? data + size_t(frame) * kIntegratedWavetableStride : NULL;
}

inline const int16_t* FactoryIntegratedWavetable(int wave) {
  return FactoryIntegratedWavetable(wave / 64, wave & 63);
}

// The same lookup spelled as an ADDRESS CONSTANT, for namespace-scope tables.
// A table initialized by calling the functions above is DYNAMICALLY
// initialized: the compiler emits a static constructor into .init_array, which
// the linker script KEEPs, so the table and every bank it names link into
// every build -- whether or not its engine is placed. That silently re-linked
// two 16,896 B banks into every palette without Chords. An address constant
// is initialized statically in .rodata, which --gc-sections reclaims together
// with the banks once nothing reaches the table. `bank` must be a literal 0-2.
#define LEGION_FACTORY_WAVE_0(frame) \
  (wav_integrated_waves_1 + (frame) * kIntegratedWavetableStride)
#define LEGION_FACTORY_WAVE_1(frame) \
  (wav_integrated_waves_2 + (frame) * kIntegratedWavetableStride)
#define LEGION_FACTORY_WAVE_2(frame) \
  (wav_integrated_waves_3 + (frame) * kIntegratedWavetableStride)
#define LEGION_FACTORY_WAVE(bank, frame) LEGION_FACTORY_WAVE_##bank(frame)

}  // namespace legion
