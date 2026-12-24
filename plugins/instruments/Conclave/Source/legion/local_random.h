#pragma once

// Copyright 2026 Rubato Audio.
// SPDX-License-Identifier: MIT
// Changed for Conclave: joined into one header, conditions resolved, brand names in comments removed.

#include "util/random.h"

// legion_util::Random's generator, run on a local copy of its state.
// legion_util::Random keeps its state in a static member, which a per-sample loop
// reloads and stores on every draw. Taking a copy at the start of the loop
// and handing it back with Commit() at the end produces exactly the same
// sequence -- as long as nothing else draws from legion_util::Random in between.



namespace legion {

class LocalRandom {
 public:
  LocalRandom() : state_(legion_util::Random::state()) { }

  // legion_util::Random::GetWord().
  inline uint32_t GetWord() {
    state_ = state_ * 1664525u + 1013904223u;
    return state_;
  }

  // legion_util::Random::GetFloat().
  inline float GetFloat() {
    return static_cast<float>(GetWord()) / 4294967296.0f;
  }

  // GetFloat, with the generator's constants passed in, so that a caller
  // can hold them in registers (see Particle::RenderStereo).
  inline float GetFloat(uint32_t multiplier, uint32_t increment) {
    state_ = state_ * multiplier + increment;
    return static_cast<float>(state_) / 4294967296.0f;
  }

  inline void Commit() const { legion_util::Random::Seed(state_); }

 private:
  uint32_t state_;
};

}  // namespace legion
