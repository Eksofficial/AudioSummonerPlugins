# Standalones (own code, 7.1 tools)

Free tools for 7.1 and game audio. Each engine is plain C++ (no JUCE) with an offline test in its `tests/` folder.

## Downmix Check
Put it on a 7.1 bus to hear and measure what your mix becomes on smaller systems. Pick the listen mode (7.1, 5.1, stereo, mono) and coefficient set (ITU, loud surrounds, Dolby style, custom); watch the lights for phase collapse, mono loss, clip risk and a dropped LFE. **LFE Guard**: bass management crossover, 120 Hz low-pass, ceiling limiter, polarity, mute, fold-LFE, normalise, output trim. 8 in / 8 out, about 1 ms latency (same in every mode).
Engine: `DownmixDsp.h` (namespace `dmx`). Test: `tests/downmix_test.cpp`.

## Loudmark
Loudness meter and auto-matcher (BS.1770-4 / EBU R128, 1/2/6/8 channels). Meters: momentary, short-term, integrated, LRA, true peak. Specs (target / ceiling / tolerance): EBU R128 -23 / -1 / 0.5, ATSC A/85 -24 / -2 / 2, Console/TV game -24 / -1 / 2, Handheld/mobile -16 / -1 / 2, Streaming -14 / -1 / 1, Custom.
- **Meter**: passthrough.
- **Match**: press Measure, play the whole clip or mix, press Stop; one exact gain is applied behind a true-peak limiter. The limiter cannot add loudness, so a target that needs more headroom than the ceiling allows reads under target and fails.
- **Ride**: slow gain rider (down over 1.5 s, up over 4 s, +-12 dB), freezes on silence.
About 3 ms latency. Engine: `LoudmarkDsp.h` (namespace `loudmark`). Test: `tests/loudmark_test.cpp`. 7.1 rears are weighted 1.41 like the sides (strict BS.1770-4 would use 1.0; `setRearSurroundsWeighted(false)`).

## Upmix71 Ambience Bed
Upmix71's second mode (UPMIX / AMBIENCE BED switch): a seeded, drifting, decorrelated 7.1 bed from a mono or stereo ambience. See `BedDsp.h` and `tests/bed_test.cpp`.
