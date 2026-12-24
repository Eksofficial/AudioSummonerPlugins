#pragma once

// Conclave, Legion: the build settings of the code in this folder, written for Conclave (see NOTICE.txt for where the rest comes from).
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

#ifndef M_PI
 #define M_PI 3.14159265358979323846
#endif
#define LEGION_WAVETABLE_PRODUCTION_AUTOSWEEP 0
#define LEGION_SHARED_WAVE_CHORD_AUTOSWEEP 0
#define LEGION_BUILD_EXTENDED_TZFM 1
#define LEGION_CORRECTED_SAMPLE_RATE 48000.0f

namespace legion
{
    constexpr bool kStereoPair = false;     // the originals' stereo render is not used: Spread works on the main and auxiliary outputs
    inline void ClearBuffer (void* buffer, size_t bytes) { std::memset (buffer, 0, bytes); }
}
